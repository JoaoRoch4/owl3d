// SPDX-License-Identifier: BSD-3-Clause

#include <owl/bake/bake.h>
#include <owl/bake/gltf.h>
#include <owl/bake/maker.h>
#include <owl/bake/tree.h>
#include <owl/external/qt/core/str.h>
#include <owl/math/vec.h>
#include <owl/model/solid.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using owl::bake::Bytes;
using owl::bake::Gltf;
using owl::bake::MeshResult;
using owl::bake::Relief;
using owl::bake::Tree;
using owl::bake::Triangle;
using owl::math::vec2;
using owl::math::vec3;
using owl::model::distancesOf;

namespace {

MeshResult readMesh(const QString& path) {
  return Gltf::open(owl::str(path)).and_then([](const Gltf& file) {
    return file.mesh();
  });
}

Bytes bytesOf(std::string_view text) {
  const auto raw = std::as_bytes(std::span(text));
  return {raw.begin(), raw.end()};
}

bool says(const MeshResult& mesh, std::string_view what) {
  return !mesh && mesh.error().message.contains(what);
}

/** The six faces of a box 2 wide around the middle, seen from outside. */
std::vector<Triangle> box() {
  std::vector<Triangle> faces;
  for (std::size_t axis = 0; axis < 3; ++axis) {
    for (const float side : {-1.0F, 1.0F}) {
      vec3 out;
      vec3 u;
      out[axis] = side;
      u[(axis + 1) % 3] = 1;
      const vec3 v = cross(out, u);
      faces.push_back({out - u - v, out + u - v, out - u + v});
      faces.push_back({out - u + v, out + u - v, out + u + v});
    }
  }
  return faces;
}

template <typename T>
QByteArray bytes(const std::vector<T>& values) {
  const auto raw = std::as_bytes(std::span(values));
  QByteArray copy(static_cast<qsizetype>(raw.size()), Qt::Uninitialized);
  std::ranges::transform(raw, copy.begin(), &std::to_integer<char>);
  return copy;
}

void write(const QString& path, const QByteArray& what) {
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
  QCOMPARE(file.write(what), what.size());
}

/** A glTF of one triangle, as Blender lays it out. */
class OneTriangle {
 public:
  QString path() const { return folder_.filePath("one.gltf"); }

  /** indices: which corners. tangents: whether it has them. */
  void save(const std::vector<std::uint16_t>& indices, bool tangents = true) {
    const std::vector<std::pair<QString, std::vector<float>>> attributes{
        {"POSITION", {0, 0, 0, 1, 0, 0, 0, 1, 0}},
        {"NORMAL", {0, 0, 1, 0, 0, 1, 0, 0, 1}},
        {"TANGENT", {1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1}},
        {"TEXCOORD_0", {0, 1, 1, 1, 0, 0}}};
    QJsonArray accessors;
    QJsonArray views;
    QByteArray data;
    const auto add = [&](const QByteArray& numbers, int type,
                         const QString& kind, int count) {
      views.append(QJsonObject{{"byteOffset", data.size()}});
      accessors.append(QJsonObject{{"bufferView", views.size() - 1},
                                   {"componentType", type},
                                   {"type", kind},
                                   {"count", count}});
      data += numbers;
      return static_cast<int>(accessors.size()) - 1;
    };
    QJsonObject places;
    for (const auto& [name, numbers] : attributes) {
      if (name == "TANGENT" && !tangents) continue;
      const auto wide = static_cast<int>(numbers.size() / 3);
      places[name] = add(bytes(numbers), 5126, QString("VEC%1").arg(wide), 3);
    }
    const int which =
        add(bytes(indices), 5123, "SCALAR", static_cast<int>(indices.size()));
    const auto texture = [](int index) {
      return QJsonObject{{"index", index}};
    };
    const QJsonObject root{
        {"buffers", QJsonArray{QJsonObject{{"uri", "one.bin"}}}},
        {"bufferViews", views},
        {"accessors", accessors},
        {"images", QJsonArray{QJsonObject{{"uri", "skin.png"}}}},
        {"textures", QJsonArray{QJsonObject{{"source", 0}}}},
        {"materials", QJsonArray{QJsonObject{
                          {"name", "skin"},
                          {"normalTexture", texture(0)},
                          {"pbrMetallicRoughness",
                           QJsonObject{{"baseColorTexture", texture(0)},
                                       {"metallicRoughnessTexture", texture(0)},
                                       {"metallicFactor", 0.5}}}}}},
        {"meshes",
         QJsonArray{QJsonObject{
             {"primitives", QJsonArray{QJsonObject{{"attributes", places},
                                                   {"indices", which},
                                                   {"material", 0}}}}}}}};
    write(folder_.filePath("one.bin"), data);
    write(folder_.filePath("skin.png"), "a picture");
    write(path(), QJsonDocument(root).toJson());
  }

 private:
  QTemporaryDir folder_;
};

}  // namespace

// tools/assets: the glTF it reads, and what it bakes out of a mesh.
class TestAssets : public QObject {
  Q_OBJECT

 private slots:
  void aGltfIsRead() {
    OneTriangle file;
    file.save({0, 1, 2});
    const auto mesh = readMesh(file.path());
    QVERIFY2(mesh.has_value(), mesh ? "" : mesh.error().message.c_str());
    QCOMPARE(mesh->corners.size(), std::size_t{3});
    QCOMPARE(mesh->opaque, (std::vector<std::uint32_t>{0, 1, 2}));
    QVERIFY(mesh->see_through.empty());
    QVERIFY((mesh->corners[1].at == vec3{1, 0, 0}));
    QVERIFY((mesh->corners[1].tangent == vec3{1, 0, 0}));
    QVERIFY((mesh->corners[2].uv == vec2{0, 0}));
    QVERIFY(mesh->material.color == bytesOf("a picture"));
    QCOMPARE(mesh->material.metal, 0.5F);
    QCOMPARE(mesh->material.rough, 1.0F);
  }

  // A glTF can't name an EXR, so the one beside its picture is taken.
  void anExrBesideAPictureIsReadInItsPlace() {
    OneTriangle file;
    file.save({0, 1, 2});
    write(QFileInfo(file.path()).dir().filePath("skin.exr"), "an EXR");
    const auto mesh = readMesh(file.path());
    QVERIFY(mesh.has_value());
    QVERIFY(mesh->material.color == bytesOf("an EXR"));
    QVERIFY(mesh->material.normal == bytesOf("an EXR"));
  }

  void aGltfThatWontDoSaysWhy() {
    OneTriangle file;
    file.save({0, 1, 2}, false);
    const auto flat = readMesh(file.path());
    QVERIFY(says(flat, "no tangents"));
    file.save({0, 1, 3});
    const auto beyond = readMesh(file.path());
    QVERIFY(says(beyond, "a corner it doesn't have"));
    file.save({0, 1});
    QVERIFY(!readMesh(file.path()));
    write(file.path(), "{ \"meshes\": [");
    const auto broken = readMesh(file.path());
    QVERIFY(says(broken, "JSON"));
    QVERIFY(!readMesh("/nowhere/one.gltf"));
  }

  // Numbers that aren't in the .bin, or wrap around: read as none, never past
  // it.
  void aGltfThatLiesAboutItsNumbersIsRefused_data() {
    QTest::addColumn<QByteArray>("was");
    QTest::addColumn<QByteArray>("says");
    QTest::newRow("more") << QByteArray(R"("count": 3)")
                          << QByteArray(R"("count": 9999)");
    QTest::newRow("less than none")
        << QByteArray(R"("count": 3)") << QByteArray(R"("count": -3)");
    QTest::newRow("far away")
        << QByteArray(R"("byteOffset": 0)")
        << QByteArray(R"("byteOffset": 9223372036854775800)");
    QTest::newRow("a view it hasn't") << QByteArray(R"("bufferView": 0)")
                                      << QByteArray(R"("bufferView": 77)");
    QTest::newRow("another type")
        << QByteArray(R"("VEC3")") << QByteArray(R"("MAT4")");
    QTest::newRow("words for numbers")
        << QByteArray(R"("count": 3)") << QByteArray(R"("count": "3")");
  }
  void aGltfThatLiesAboutItsNumbersIsRefused() {
    QFETCH(const QByteArray, was);
    QFETCH(const QByteArray, says);
    OneTriangle file;
    file.save({0, 1, 2});
    QFile gltf(file.path());
    QVERIFY(gltf.open(QIODevice::ReadOnly));
    QByteArray text = gltf.readAll();
    gltf.close();
    QVERIFY(text.contains(was));
    write(file.path(), text.replace(was, says));
    QVERIFY(!readMesh(file.path()));
  }

  void theTreeFindsTheNearestAndTheFirst() {
    const Tree tree(box());
    QVERIFY(std::abs(tree.distance({0, 3, 0}) - 2) < 1e-5F);
    QVERIFY(std::abs(tree.distance({0.25F, 0, 0}) - 0.75F) < 1e-5F);
    QVERIFY(std::abs(tree.distance({2, 2, 0}) - std::sqrt(2.0F)) < 1e-5F);
    const auto from_outside = tree.first({0.1F, 0.2F, 4}, {0, 0, -1}, 9);
    QVERIFY(from_outside && !from_outside->back);
    QVERIFY(std::abs(from_outside->far - 3) < 1e-5F);
    const auto from_inside = tree.first({0.1F, 0.2F, 0}, {0, 0, -1}, 9);
    QVERIFY(from_inside && from_inside->back);
    QVERIFY(!tree.first({0.1F, 0.2F, 4}, {0, 0, -1}, 2));
    QVERIFY(!tree.first({0.1F, 0.2F, 4}, {0, 0, 1}, 9));
  }

  void theDistancesAreNegativeInside() {
    const owl::model::Solid solid(
        distancesOf(Tree(box()), {1, 1, 1},
                    {.cell = 0.1F, .margin = 0.3F, .furthest = 0.5F}));
    QVERIFY(std::abs(solid.outside({0, 1.2F, 0}) - 0.2F) < 0.02F);
    QVERIFY(std::abs(solid.outside({0, 0.8F, 0}) + 0.2F) < 0.02F);
    // None is over the furthest.
    QVERIFY(std::abs(solid.outside({0, 0, 0}) + 0.5F) < 0.02F);
  }

  // A whole .blend, with no Blender (tests/data/make_scene.py).
  void aBlendIsMadeAScene() {
    const QTemporaryDir folder;
    QProcess python;
    python.start("python3", {"-m", "zipfile", "-e", TEST_DATA "/scene.zip",
                             folder.path()});
    QVERIFY(python.waitForFinished());
    const std::filesystem::path blend =
        folder.filePath("scene.blend").toStdString();
    const auto made = owl::bake::makeScene(blend, 16);
    QVERIFY2(made, made ? "" : made.error().message.c_str());
    QCOMPARE(made->scene.things.size(), 3U);
    QCOMPARE(made->lacks, std::vector<std::string>{"words: text"});
    // Its pictures are KTX2 files now, and what lands on it is worked out.
    QCOMPARE(made->scene.textures.size(), 2U);
    for (const auto& texture : made->scene.textures) {
      QCOMPARE(texture.width, 0U);
      QCOMPARE(texture.bytes[1], std::byte{'K'});
    }
    QVERIFY(made->scene.solid.has_value());
    const auto file = made->scene.bytes();
    const auto back = owl::model::Scene::read(file);
    QVERIFY(back && back->bytes() == file);
    // Its size is known before any of that.
    const auto outline = owl::bake::outlineOf(blend);
    QVERIFY(outline && outline->scene.triangles() == 542);
    // No picture of its heights: it is no material of Poly Haven's.
    QVERIFY(!owl::bake::makeMaterial(blend, 0.01F));
  }

  void aCrackSeesLessOfThePlace() {
    constexpr int kSide = 64;
    Relief relief{.heights = std::vector<float>(kSide * kSide, 1.0F),
                  .side = kSide,
                  .deep = 0.05F};
    QCOMPARE(std::ranges::min(occlusionOf(relief)), 1.0F);
    for (int x = 0; x < kSide; ++x) {
      for (const int y : {31, 32}) {
        relief.heights[static_cast<std::size_t>((y * kSide) + x)] = 0;
      }
    }
    const std::vector<float> open = occlusionOf(relief);
    QVERIFY(open[(32 * kSide) + 5] < 0.7F);
    QCOMPARE(open[(8 * kSide) + 5], 1.0F);
  }
};

QTEST_GUILESS_MAIN(TestAssets)
#include "tst_assets.moc"
