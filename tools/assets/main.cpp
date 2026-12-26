// SPDX-License-Identifier: BSD-3-Clause

// owl3d-assets: what the app carries, made from what people make (the user,
// 2026-12-26: "Adicione esse modelo no owl3d", "Faz em c++"). README.md, in
// this folder, says how.
//
//   owl3d-assets model <model.gltf> <out/name>   name.owl3, all of it
//   owl3d-assets material <any.gltf> <out/name> <heights> <relief>
//                                                its first material's textures
//   owl3d-assets unpack <file> <out/name>        a .owl3's or .ktx2's, as
//                                                PNG, or EXR if name.exr
//   owl3d-assets shaders <folder> <out folder>   the .slang, as OpenGL ES
//
// Only textures: owl3d-textures.

#include <QCoreApplication>
#include <QFile>
#include <QStringList>
#include <QTextStream>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vkc/vkc.hpp>

#include "bake.h"
#include "gltf.h"
#include "model.h"
#include "pictures.h"

namespace {

using Done = std::expected<void, QString>;
using Failed = std::unexpected<QString>;
using owl::image::ExrValues;
using owl::pbr::Vertex;
using owl3d::Model;

/** The model's longest side, in units: the cube's is 2. */
constexpr float kLongest = 3.2F;
constexpr float kCell = 0.04F;
constexpr float kMargin = 0.2F;
constexpr float kFurthest = 0.4F;
/** Within it, what is in the way darkens a crack. */
constexpr float kShade = 0.65F;
/** Shades are soft: half the pictures' side is plenty. */
constexpr int kOcclusionSide = 1024;

/** What pictures.h's functions give, with this program's errors. */
template <typename T>
std::expected<T, QString> told(std::expected<T, std::string> result,
                               const QString& of = {}) {
  return std::move(result).transform_error(
      [&](const std::string& why) { return of + QString::fromStdString(why); });
}

/** An EXR's numbers are taken as they are, as an 8-bit picture's: Poly Haven's
 * have the same ones, the colors' too. */
std::expected<owl::image::Pixels, QString> pictureOf(const QByteArray& file,
                                                     const QString& of) {
  return told(readPicture(std::as_bytes(std::span(file)), ExrValues::kNumbers),
              of + ": ");
}

std::uint32_t packed(QVector3D way, int side = 0) {
  return owl::pbr::packed({way.x(), way.y(), way.z()}, side);
}

/** Puts mesh in the middle of the world, its longest side level and across,
 * kLongest long; half of each of its sides. */
QVector3D settle(Mesh& mesh) {
  QVector3D low = mesh.corners.front().at;
  QVector3D high = low;
  for (const Mesh::Corner& corner : mesh.corners) {
    for (int axis = 0; axis < 3; ++axis) {
      low[axis] = std::min(low[axis], corner.at[axis]);
      high[axis] = std::max(high[axis], corner.at[axis]);
    }
  }
  const QVector3D middle = (low + high) / 2;
  QVector3D half = (high - low) / 2;
  const bool turn = half.z() > half.x();
  // A quarter turn about y: z comes to x.
  const auto turned = [&](QVector3D v) {
    return turn ? QVector3D(v.z(), v.y(), -v.x()) : v;
  };
  if (turn) half = {half.z(), half.y(), half.x()};
  const float scale = kLongest / 2 / std::max({half.x(), half.y(), half.z()});
  for (Mesh::Corner& corner : mesh.corners) {
    corner.at = turned(corner.at - middle) * scale;
    corner.normal = turned(corner.normal);
    corner.tangent = turned(corner.tangent);
  }
  return half * scale;
}

/** How opaque a pane of glass is, where its picture doesn't say. */
constexpr float kPane = 0.18F;

/** How opaque each corner is: the see-through picture's alpha there. One with
 * no alpha at all, as a JPEG, is of glass. */
std::expected<std::vector<float>, QString> opacityOf(const Mesh& mesh) {
  std::vector<float> opaque(mesh.corners.size(), 1.0F);
  if (mesh.see_through.empty()) return opaque;
  const auto picture =
      pictureOf(mesh.see_through_color, "the see-through picture");
  if (!picture) return Failed(picture.error());
  const auto texel = [](float at, int side) {
    return std::clamp(static_cast<int>(at * static_cast<float>(side)), 0,
                      side - 1);
  };
  for (const std::uint32_t i : mesh.see_through) {
    const QVector2D uv = mesh.corners[i].uv;
    const std::byte* const row =
        picture->row(texel(uv.y(), picture->size.height));
    const auto x = static_cast<std::size_t>(texel(uv.x(), picture->size.width));
    opaque[i] =
        static_cast<float>(std::to_integer<int>(row[(x * 4) + 3])) / 255;
  }
  if (std::ranges::all_of(mesh.see_through,
                          [&](std::uint32_t i) { return opaque[i] == 1.0F; })) {
    for (const std::uint32_t i : mesh.see_through) opaque[i] = kPane;
  }
  return opaque;
}

/** Each corner once, in the order the triangles meet them. */
void fill(Model& model, const Mesh& mesh, std::span<const float> opaque) {
  const auto code = [](float x, float whole) {
    return std::lround(std::clamp(x, -1.0F, 1.0F) * whole);
  };
  std::map<std::tuple<std::array<std::int16_t, 4>, std::uint32_t, std::uint32_t,
                      std::array<std::uint16_t, 2>>,
           std::uint32_t>
      met;
  const auto add = [&](std::uint32_t i) {
    const Mesh::Corner& corner = mesh.corners[i];
    const auto place = [&](float x) {
      return static_cast<std::int16_t>(code(x / model.reach, 32767));
    };
    const auto spot = [&](float x) {
      return static_cast<std::uint16_t>(code(std::max(x, 0.0F), 65535));
    };
    const Vertex vertex{
        .at = {place(corner.at.x()), place(corner.at.y()), place(corner.at.z()),
               static_cast<std::int16_t>(code(opaque[i], 32767))},
        .normal = packed(corner.normal),
        .tangent = packed(corner.tangent, corner.side < 0 ? -1 : 1),
        .uv = {spot(corner.uv.x()), spot(corner.uv.y())}};
    const auto [found, fresh] =
        met.try_emplace({vertex.at, vertex.normal, vertex.tangent, vertex.uv},
                        static_cast<std::uint32_t>(model.vertices.size()));
    if (fresh) model.vertices.push_back(vertex);
    model.indices.push_back(found->second);
  };
  std::ranges::for_each(mesh.opaque, add);
  model.opaque = static_cast<std::uint32_t>(model.indices.size());
  std::ranges::for_each(mesh.see_through, add);
}

/**
 * The three pictures a material is drawn with, as KTX2 files: color, normal and
 * arm, three numbers in one. open is its ambient occlusion, side x side
 * of it; then come the roughness and, of a model, the metalness. Of a wall,
 * which is of no metal, the height (relief's).
 */
std::expected<Model::Pictures, QString> picturesOf(
    const Material& material, std::span<const float> open, int side,
    const Relief* relief = nullptr) {
  auto color = pictureOf(material.color, "the color");
  if (!color) return Failed(color.error());
  // How opaque it is went to the corners (opacityOf()).
  for (int y = 0; y < color->size.height; ++y) {
    const std::span row(color->row(y),
                        static_cast<std::size_t>(color->size.width) * 4);
    for (std::size_t i = 3; i < row.size(); i += 4) row[i] = std::byte{255};
  }
  const auto normal = pictureOf(material.normal, "the normals");
  if (!normal) return Failed(normal.error());
  auto arm = pictureOf(material.rough_metal, "the roughness");
  if (!arm) return Failed(arm.error());
  const auto code = [](float x) {
    return static_cast<std::byte>(std::lround(std::clamp(x, 0.0F, 1.0F) * 255));
  };
  const auto number = [](std::byte from) {
    return static_cast<float>(std::to_integer<int>(from)) / 255;
  };
  for (int y = 0; y < arm->size.height; ++y) {
    std::byte* const row = arm->row(y);
    for (int x = 0; x < arm->size.width; ++x) {
      // The same place in a picture of another size.
      const auto within = [&](int its) {
        return (static_cast<std::size_t>(y * its / arm->size.height) *
                static_cast<std::size_t>(its)) +
               static_cast<std::size_t>(x * its / arm->size.width);
      };
      std::byte* const texel = row + (static_cast<std::size_t>(x) * 4);
      texel[0] = code(open[within(side)]);
      texel[1] = code(number(texel[1]) * material.rough);
      texel[2] = code(relief != nullptr ? relief->heights[within(relief->side)]
                                        : number(texel[2]) * material.metal);
    }
  }
  Model::Pictures made;
  const auto put = [](std::vector<std::byte>& into,
                      const owl::image::Pixels& pixels) -> Done {
    return told(textureOf(pixels)).transform([&](std::vector<std::byte> ktx2) {
      into = std::move(ktx2);
    });
  };
  return put(made.color, *color)
      .and_then([&] { return put(made.normal, *normal); })
      .and_then([&] { return put(made.arm, *arm); })
      .transform([&] { return std::move(made); });
}

/** A picture of heights, all but its few extremes from 0 to 1. */
std::expected<Relief, QString> reliefOf(const QString& path, float deep) {
  const auto picture =
      told(readFile(path.toStdString()).and_then([](const auto& file) {
        return readPicture(file, ExrValues::kNumbers);
      }),
           path + ": ");
  if (!picture) return Failed(picture.error());
  if (picture->size.width != picture->size.height) {
    return Failed(path + " isn't square");
  }
  Relief relief{.heights = {}, .side = picture->size.width, .deep = deep};
  for (int y = 0; y < relief.side; ++y) {
    for (int x = 0; x < relief.side; ++x) {
      relief.heights.push_back(static_cast<float>(std::to_integer<int>(
          picture->row(y)[static_cast<std::size_t>(x) * 4])));
    }
  }
  std::vector<float> sorted = relief.heights;
  std::ranges::sort(sorted);
  const float low = sorted[sorted.size() / 200];
  const float high = sorted[sorted.size() - 1 - (sorted.size() / 200)];
  for (float& height : relief.heights) {
    height =
        std::clamp((height - low) / std::max(high - low, 1.0F), 0.0F, 1.0F);
  }
  return relief;
}

Done makeModel(const QStringList& words) {
  const QString& from = words[0];
  const QString& to = words[1];
  auto mesh = readMesh(from);
  if (!mesh) return Failed(mesh.error());
  const QVector3D half = settle(*mesh);
  const auto opaque = opacityOf(*mesh);
  if (!opaque) return Failed(opaque.error());
  const Tree tree(trianglesOf(*mesh));
  Model model{
      .vertices = {},
      .indices = {},
      .opaque = 0,
      .reach = std::max({half.x(), half.y(), half.z()}),
      .skin = owl3d::Solid(distancesOf(tree, half, kCell, kMargin, kFurthest)),
      .pictures = {}};
  fill(model, *mesh, *opaque);
  QTextStream(stdout) << model.vertices.size() << " vertices, "
                      << model.indices.size() / 3 << " triangles, "
                      << model.skin.grid().away.size() << " distances\n";
  return picturesOf(mesh->material,
                    occlusionOf(*mesh, tree, kOcclusionSide, kShade),
                    kOcclusionSide)
      .and_then([&](Model::Pictures pictures) {
        model.pictures = std::move(pictures);
        return told(writeFile((to + ".owl3").toStdString(), writeModel(model)));
      });
}

Done makeMaterial(const QStringList& words) {
  const auto material = readMaterial(words[0]);
  if (!material) return Failed(material.error());
  // Of the cube's face, 2 units wide; Look::relief (cubeview.cpp).
  const float deep = words[3].toFloat() / 2;
  if (deep <= 0) return Failed(words[3] + ": a relief is in units, as 0.05");
  const auto relief = reliefOf(words[2], deep);
  if (!relief) return Failed(relief.error());
  return picturesOf(*material, occlusionOf(*relief), relief->side, &*relief)
      .and_then([&](const Model::Pictures& made) {
        const auto put = [&](const char* what,
                             const std::vector<std::byte>& ktx2) {
          const QString path = words[1] + what + ".ktx2";
          return told(writeFile(path.toStdString(), ktx2));
        };
        return put("_color", made.color)
            .and_then([&] { return put("_normal", made.normal); })
            .and_then([&] { return put("_arm", made.arm); });
      });
}

/** skins.slang's wallFragment: skins.wallFragment.gles. In OpenGL ES 3.1's, as
 * the app's others: Android's emulator has no more. */
Done makeShaders(const QStringList& words) {
  const QString& from = words[0];
  const QString& to = words[1];
  const std::filesystem::path folder = from.toStdString();
  const auto built = vkc::build(
      folder, {.includes = {PBR_SHADERS}, .gles = true, .gles_version = 310});
  if (!built) return Failed(QString::fromStdString(built.error().report()));
  for (const auto& text : std::filesystem::directory_iterator(folder / "spv")) {
    if (text.path().extension() != ".gles") continue;
    QString name = QString::fromStdString(text.path().filename().string());
    QFile file(text.path());
    if (!file.open(QIODevice::ReadOnly)) return Failed(file.errorString());
    const QByteArray made = file.readAll().replace(
        "// vkg 1\n", "// vkg 1\n// Made by owl3d-assets from " +
                          name.section('.', 0, 1).toUtf8() +
                          ": change that one.\n");
    const QString path = to + '/' + name.remove(".slang");
    if (const Done done =
            told(writeFile(path.toStdString(), std::as_bytes(std::span(made))));
        !done) {
      return done;
    }
  }
  return {};
}

/**
 * A model's three pictures, or a texture's one, as PNG files, or as EXR ones
 * with the same numbers if the name to write ends so.
 */
Done unpack(const QStringList& words) {
  const auto file = told(readFile(words[0].toStdString()), words[0] + ": ");
  if (!file) return Failed(file.error());
  const bool exr = words[1].endsWith(QLatin1StringView(".exr"));
  const QString name = exr ? words[1].chopped(4) : words[1];
  const auto put = [&](const char* what, std::span<const std::byte> ktx2) {
    const QString path = name + what + (exr ? ".exr" : ".png");
    return told(exr ? exrOf(ktx2) : pngOf(ktx2), path + ": ")
        .and_then([&](const std::vector<std::byte>& made) {
          return told(writeFile(path.toStdString(), made));
        });
  };
  const auto model = owl3d::readModel(*file);
  if (!model) return put("", *file);
  return put("_color", model->pictures.color)
      .and_then([&] { return put("_normal", model->pictures.normal); })
      .and_then([&] { return put("_arm", model->pictures.arm); });
}

struct Command {
  const char* name;
  const char* words; /**< What it takes. */
  int count;         /**< How many they are. */
  Done (*make)(const QStringList& words);
};
constexpr std::array kCommands{
    Command{.name = "model",
            .words = "<model.gltf> <out/name>",
            .count = 2,
            .make = &makeModel},
    Command{.name = "material",
            .words = "<any.gltf> <out/name> <heights.png> <relief>",
            .count = 4,
            .make = &makeMaterial},
    Command{.name = "unpack",
            .words = "<file.owl3 or .ktx2> <out/name or name.exr>",
            .count = 2,
            .make = &unpack},
    Command{.name = "shaders",
            .words = "<folder of .slang> <out folder>",
            .count = 2,
            .make = &makeShaders}};

}  // namespace

int main(int argc, char* argv[]) {
  const QCoreApplication app(argc, argv);
  const QStringList words = QCoreApplication::arguments();
  const auto command =
      std::ranges::find_if(kCommands, [&](const Command& known) {
        return words.size() == known.count + 2 &&
               words[1] == QLatin1StringView(known.name);
      });
  QTextStream err(stderr);
  if (command == kCommands.end()) {
    for (const Command& known : kCommands) {
      err << "owl3d-assets " << known.name << ' ' << known.words << '\n';
    }
    return 2;
  }
  if (const Done done = command->make(words.mid(2)); !done) {
    err << done.error() << '\n';
    return 1;
  }
  return 0;
}
