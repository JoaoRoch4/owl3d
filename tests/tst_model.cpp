// SPDX-License-Identifier: BSD-3-Clause

#include <QElapsedTimer>
#include <QTest>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <span>
#include <vector>

#include "cubeworld.h"
#include "drawparts.h"
#include "model.h"
#include "shape.h"
#include "solid.h"

using owl3d::CubeWorld;
using owl3d::Model;
using owl3d::readModel;
using owl3d::Solid;

namespace {

/** A ball of radius 1 in the middle, by its distances. */
Solid ball() {
  Solid::Grid grid{.size = {31, 31, 31},
                   .first = {-1.5F, -1.5F, -1.5F},
                   .cell = 0.1F,
                   .away = {}};
  for (int z = 0; z < 31; ++z) {
    for (int y = 0; y < 31; ++y) {
      for (int x = 0; x < 31; ++x) {
        const QVector3D at =
            grid.first +
            (0.1F * QVector3D(static_cast<float>(x), static_cast<float>(y),
                              static_cast<float>(z)));
        grid.away.push_back(at.length() - 1);
      }
    }
  }
  return Solid(std::move(grid));
}

Model triangle() {
  Model model{.vertices = {},
              .indices = {0, 1, 2},
              .opaque = 3,
              .reach = 1.5F,
              .skin = ball(),
              .pictures = {.color = {std::byte{1}, std::byte{2}},
                           .normal = {std::byte{3}},
                           .arm = {}}};
  for (std::int16_t i = 0; i < 3; ++i) {
    model.vertices.push_back(
        {.at = {i, 0, 0, 32767}, .normal = 1, .tangent = 2, .uv = {0, 65535}});
  }
  return model;
}

}  // namespace

// The models' file, what the confetti lands on, and the one the app has.
class TestModel : public QObject {
  Q_OBJECT

 private slots:
  void aFileComesBackAsItWas() {
    const Model model = triangle();
    const auto back = readModel(owl3d::writeModel(model));
    QVERIFY(back.has_value());
    QCOMPARE(back->vertices, model.vertices);
    QCOMPARE(back->indices, model.indices);
    QCOMPARE(back->opaque, model.opaque);
    QCOMPARE(back->reach, model.reach);
    QVERIFY(back->pictures.color == model.pictures.color);
    QVERIFY(back->pictures.normal == model.pictures.normal);
    QVERIFY(back->pictures.arm.empty());
    QCOMPARE(back->skin.grid().size, model.skin.grid().size);
    QVERIFY(std::abs(back->skin.outside({1.2F, 0, 0}) - 0.2F) < 0.001F);
  }

  void aBrokenFileIsRefused() {
    std::vector<std::byte> file = owl3d::writeModel(triangle());
    QVERIFY(!readModel({}).has_value());
    QVERIFY(!readModel(std::span(file).first(file.size() - 1)).has_value());
    file.push_back({});
    QVERIFY(!readModel(file).has_value());
    file.pop_back();
    QVERIFY(readModel(file).has_value());
    file[0] = std::byte{'X'};
    QVERIFY(!readModel(file).has_value());
    // A corner that isn't there.
    Model model = triangle();
    model.indices[2] = 3;
    QVERIFY(!readModel(owl3d::writeModel(model)).has_value());
  }

  void aSolidKnowsItsWayOut() {
    const Solid solid = ball();
    QVERIFY(std::abs(solid.outside({0, 1.25F, 0}) - 0.25F) < 0.01F);
    QVERIFY(solid.outside({0, 0.5F, 0}) < 0);
    QVERIFY((solid.outward({0, 0, -1.1F}) - QVector3D(0, 0, -1)).length() <
            0.02F);
    // Past the grid too, and as far as that.
    QVERIFY(solid.outside({9, 0, 0}) >= 7.5F);
    QCOMPARE(solid.outward({9, 0, 0}), QVector3D(1, 0, 0));
    // The very middle has no way out: up.
    QCOMPARE(solid.outward({0, 0, 0}), QVector3D(0, 1, 0));
  }

  void theConfettiLandsOnASolid() {
    const auto solid = std::make_shared<const Solid>(ball());
    CubeWorld world(7);
    world.setSolid(solid);
    int lying = 0;
    for (int step = 0; step < 60 * 20; ++step) {
      world.step(1.0F / 60);
      if (step < 60 * 5) continue;  // What began inside the ball came out.
      for (const CubeWorld::Piece& piece : world.pieces()) {
        const float away =
            solid->outside(world.turned().inverted().rotatedVector(piece.at));
        QVERIFY(away > -0.05F);
        if (piece.lying) ++lying;
      }
    }
    QVERIFY(lying > 1000);
    // Its depth hides it: no piece needs to go before it.
    QCOMPARE(world.order().behind, std::size_t{0});
  }

  // Every shape: its corners are on its skin, its triangles look out and close
  // it, its pictures are upright, and the confetti's grid agrees with it.
  void aShapeIsWhole_data() {
    QTest::addColumn<int>("which");
    for (std::size_t i = 1; i < owl3d::kShapes.size(); ++i) {
      QTest::newRow(qPrintable(owl3d::shapeNames().at(static_cast<int>(i))))
          << static_cast<int>(i);
    }
  }
  void aShapeIsWhole() {
    QFETCH(const int, which);
    const owl3d::Shape shape =
        owl3d::kShapes.at(static_cast<std::size_t>(which));
    QElapsedTimer time;
    time.start();
    const Model model = owl3d::modelOf(shape);
    qInfo("%zu triangles in %lld ms", model.indices.size() / 3, time.elapsed());
    QVERIFY(model.reach > 0.9F && model.reach < 1.6F);
    QCOMPARE(model.opaque, static_cast<std::uint32_t>(model.indices.size()));
    const auto place = [&](std::uint32_t i) {
      const auto& at = model.vertices[i].at;
      return QVector3D(at[0], at[1], at[2]) * (model.reach / 32767);
    };
    for (std::uint32_t i = 0; i < model.vertices.size(); ++i) {
      QVERIFY(std::abs(owl3d::outsideOf(shape, place(i))) < 0.002F);
    }
    // The volume, by the triangles: only of a closed skin that looks out does
    // it come out as the grid's.
    double volume = 0;
    for (std::size_t i = 0; i < model.indices.size(); i += 3) {
      const QVector3D a = place(model.indices[i]);
      const QVector3D b = place(model.indices[i + 1]);
      const QVector3D c = place(model.indices[i + 2]);
      volume += QVector3D::dotProduct(a, QVector3D::crossProduct(b, c)) / 6.0;
      const QVector3D middle = (a + b + c) / 3;
      const QVector3D out = QVector3D::crossProduct(b - a, c - a);
      const QVector3D way = owl3d::outwardOf(shape, middle);
      // None looks in; the slivers in a corner may lean.
      QVERIFY(QVector3D::dotProduct(out, way) >= 0);
      if (out.length() > 2e-4F) {
        QVERIFY(QVector3D::dotProduct(out / out.length(), way) > 0.5F);
      }
    }
    const Solid::Grid& grid = model.skin.grid();
    // How much of each cell is inside.
    double cells = 0;
    for (const float away : grid.away) {
      cells += std::clamp(0.5F - (away / grid.cell), 0.0F, 1.0F);
    }
    const double cell = grid.cell;
    QVERIFY2(std::abs(volume / (cells * cell * cell * cell) - 1) < 0.02,
             qPrintable(QString::number(volume)));
    QVERIFY(std::abs(model.skin.outside({0.3F, 1.3F, 0.2F}) -
                     owl3d::outsideOf(shape, {0.3F, 1.3F, 0.2F})) < 0.02F);
  }

  void theConfettiFallsThroughARing() {
    const auto ring =
        std::make_shared<const Model>(owl3d::modelOf(owl3d::Shape::kRing));
    // Its middle is empty, and the tube isn't.
    QVERIFY(ring->skin.outside({0, 0, 0}) > 0.3F);
    QVERIFY(ring->skin.outside({0, 0.92F, 0}) < -0.3F);
  }

  // The models the app carries, each with its three pictures.
  void aModelOfTheAppIsWhole_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<int>("triangles");
    QTest::addColumn<int>("see_through"); /**< Of them. */
    QTest::newRow("compressor") << "compressor" << 79042 << 256;
    QTest::newRow("chest") << "chest" << 103330 << 0;
    QTest::newRow("lantern") << "lantern" << 33902 << 3072;
    QTest::newRow("ukulele") << "ukulele" << 8912 << 0;
    QTest::newRow("moviecamera") << "moviecamera" << 18682 << 2068;
    QTest::newRow("barrel") << "barrel" << 2682 << 0;
  }
  void aModelOfTheAppIsWhole() {
    QFETCH(const QString, name);
    QFETCH(const int, triangles);
    QFETCH(const int, see_through);
    const QByteArray file = owl3d::bytesOf(":/demo/" + name + ".owl3");
    const auto model = readModel(std::as_bytes(std::span(file)));
    QVERIFY(model.has_value());
    QCOMPARE(static_cast<int>(model->indices.size() / 3), triangles);
    QCOMPARE(static_cast<int>((model->indices.size() - model->opaque) / 3),
             see_through);
    QVERIFY(std::abs(model->reach - 1.6F) < 0.001F);
    // Its pictures, each a KTX2 file by its first bytes.
    constexpr std::array kKtx2{std::byte{0xAB}, std::byte{'K'}, std::byte{'T'},
                               std::byte{'X'},  std::byte{' '}, std::byte{'2'}};
    for (const auto* picture : {&model->pictures.color, &model->pictures.normal,
                                &model->pictures.arm}) {
      QVERIFY(picture->size() > kKtx2.size());
      QVERIFY(
          std::ranges::equal(std::span(*picture).first(kKtx2.size()), kKtx2));
    }
    // It has an inside for the confetti to stay out of, and an outside.
    QVERIFY(std::ranges::min(model->skin.grid().away) < -0.01F);
    QVERIFY(model->skin.outside({1.7F, 1.7F, 1.7F}) > 0);
  }
};

QTEST_MAIN(TestModel)
#include "tst_model.moc"
