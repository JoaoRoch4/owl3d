// SPDX-License-Identifier: BSD-3-Clause

#include "gltf.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVector4D>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <span>
#include <utility>

namespace {

using Failed = std::unexpected<QString>;

// glTF's componentType.
constexpr int kUShort = 5123;
constexpr int kUInt = 5125;
constexpr int kFloat = 5126;

std::expected<QByteArray, QString> bytesOf(const QString& path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    return Failed(path + ": " + file.errorString());
  }
  return file.readAll();
}

/** One .gltf, its .bin and what they say. */
class Reader {
 public:
  static std::expected<Reader, QString> open(const QString& path) {
    const auto text = bytesOf(path);
    if (!text) return Failed(text.error());
    Reader reader;
    reader.folder_ = QFileInfo(path).dir();
    QJsonParseError broken;
    reader.root_ = QJsonDocument::fromJson(*text, &broken).object();
    if (broken.error != QJsonParseError::NoError) {
      return Failed(path + ": its JSON: " + broken.errorString());
    }
    // A material alone has no numbers of its own.
    const QString bin = reader.root_["buffers"][0]["uri"].toString();
    if (bin.isEmpty()) return reader;
    auto data = bytesOf(reader.folder_.filePath(bin));
    if (!data) return Failed(data.error());
    reader.data_ = std::move(*data);
    return reader;
  }

  const QJsonObject& root() const { return root_; }

  /** Accessor which's numbers, wide of them each; empty if it isn't so. */
  template <typename T>
  std::vector<T> numbers(int which, int type, int wide) const {
    const QJsonValue accessor = root_["accessors"][which];
    static constexpr std::array kTypes{"SCALAR", "VEC2", "VEC3", "VEC4"};
    if (accessor["componentType"].toInt() != type ||
        accessor["type"].toString() !=
            QLatin1StringView(kTypes.at(static_cast<std::size_t>(wide - 1)))) {
      return {};
    }
    const QJsonValue view =
        root_["bufferViews"][accessor["bufferView"].toInt()];
    // Blender packs each accessor's numbers together.
    if (view["byteStride"].toInt(0) != 0) return {};
    const qsizetype from =
        view["byteOffset"].toInt(0) + accessor["byteOffset"].toInt(0);
    const qsizetype count = accessor["count"].toInt(0);
    const auto each =
        static_cast<qsizetype>(static_cast<std::size_t>(wide) * sizeof(T));
    if (from < 0 || from > data_.size() || count < 0 ||
        count > (data_.size() - from) / each) {
      return {};
    }
    std::vector<T> values(static_cast<std::size_t>(count * wide));
    std::memcpy(values.data(), data_.constData() + from,
                values.size() * sizeof(T));
    return values;
  }

  /** What a material's pictures are; the error names one it lacks. */
  std::expected<Material, QString> material(const QJsonValue& from) const {
    const QJsonValue pbr = from["pbrMetallicRoughness"];
    Material material{
        .color = picture(pbr["baseColorTexture"]),
        .normal = picture(from["normalTexture"]),
        .rough_metal = picture(pbr["metallicRoughnessTexture"]),
        .rough = static_cast<float>(pbr["roughnessFactor"].toDouble(1)),
        .metal = static_cast<float>(pbr["metallicFactor"].toDouble(1))};
    if (material.color.isEmpty() || material.normal.isEmpty() ||
        material.rough_metal.isEmpty()) {
      return Failed(from["name"].toString() +
                    ": it needs pictures of its color, its normals, and its "
                    "roughness or metalness");
    }
    return material;
  }

  /**
   * The file of the picture a material's texture is; empty if none. A glTF
   * can't name an EXR: one of the same name, beside the picture, is read in
   * its place.
   */
  QByteArray picture(const QJsonValue& texture) const {
    if (!texture.isObject()) return {};
    const QJsonValue source =
        root_["textures"][texture["index"].toInt()]["source"];
    const QString name = root_["images"][source.toInt()]["uri"].toString();
    if (name.isEmpty()) return {};
    const QFileInfo picture(folder_.filePath(name));
    const QString exr =
        picture.dir().filePath(picture.completeBaseName() + ".exr");
    return bytesOf(QFileInfo::exists(exr) ? exr : picture.filePath())
        .value_or(QByteArray());
  }

 private:
  QDir folder_;
  QJsonObject root_;
  QByteArray data_;
};

/** Adds one of the mesh's primitives; what it lacks, or nothing. */
QString add(Mesh& mesh, const Reader& gltf, const QJsonValue& primitive) {
  const QJsonValue attributes = primitive["attributes"];
  const auto floats = [&](const char* name, int wide) {
    return gltf.numbers<float>(attributes[QLatin1StringView(name)].toInt(-1),
                               kFloat, wide);
  };
  const auto at = floats("POSITION", 3);
  const auto normal = floats("NORMAL", 3);
  const auto tangent = floats("TANGENT", 4);
  const auto uv = floats("TEXCOORD_0", 2);
  const std::size_t count = at.size() / 3;
  if (count == 0) return "no positions";
  if (normal.size() != at.size()) return "no normals";
  if (uv.size() != count * 2) return "no UVs";
  if (tangent.size() != count * 4) {
    return "no tangents: in Blender, add a Triangulate modifier and export "
           "with Data > Mesh > Tangents";
  }
  const auto first = static_cast<std::uint32_t>(mesh.corners.size());
  for (std::size_t i = 0; i < count; ++i) {
    const std::span p = std::span(at).subspan(i * 3, 3);
    const std::span n = std::span(normal).subspan(i * 3, 3);
    const std::span t = std::span(tangent).subspan(i * 4, 4);
    mesh.corners.push_back({.at = {p[0], p[1], p[2]},
                            .normal = {n[0], n[1], n[2]},
                            .tangent = {t[0], t[1], t[2]},
                            .side = t[3],
                            .uv = {uv[i * 2], uv[(i * 2) + 1]}});
  }

  const QJsonValue material =
      gltf.root()["materials"][primitive["material"].toInt()];
  const bool blends = material["alphaMode"].toString() == "BLEND";
  const int which = primitive["indices"].toInt(-1);
  std::vector<std::uint32_t>& into = blends ? mesh.see_through : mesh.opaque;
  const std::size_t before = into.size();
  for (const std::uint16_t index :
       gltf.numbers<std::uint16_t>(which, kUShort, 1)) {
    into.push_back(first + index);
  }
  for (const std::uint32_t index :
       gltf.numbers<std::uint32_t>(which, kUInt, 1)) {
    into.push_back(first + index);
  }
  if (into.size() == before) return "no indices";
  if ((into.size() - before) % 3 != 0) return "its indices aren't triangles";
  if (std::ranges::max(std::span(into).subspan(before)) >=
      mesh.corners.size()) {
    return "a triangle on a corner it doesn't have";
  }
  if (blends) {
    mesh.see_through_color =
        gltf.picture(material["pbrMetallicRoughness"]["baseColorTexture"]);
    return {};
  }
  auto worn = gltf.material(material);
  if (!worn) return worn.error();
  mesh.material = std::move(*worn);
  return {};
}

}  // namespace

std::expected<Mesh, QString> readMesh(const QString& path) {
  const auto gltf = Reader::open(path);
  if (!gltf) return Failed(gltf.error());
  const QJsonArray meshes = gltf->root()["meshes"].toArray();
  if (meshes.size() != 1) {
    return Failed(QString("%1: %2 meshes; join them into one")
                      .arg(path)
                      .arg(meshes.size()));
  }
  Mesh mesh;
  for (const QJsonValue& primitive : meshes[0]["primitives"].toArray()) {
    if (const QString lacks = add(mesh, *gltf, primitive); !lacks.isEmpty()) {
      return Failed(path + ": " + lacks);
    }
  }
  if (mesh.opaque.empty()) return Failed(path + ": nothing solid in it");
  return mesh;
}

std::expected<Material, QString> readMaterial(const QString& path) {
  const auto gltf = Reader::open(path);
  if (!gltf) return Failed(gltf.error());
  auto material = gltf->material(gltf->root()["materials"][0]);
  if (!material) return Failed(path + ": " + material.error());
  return material;
}
