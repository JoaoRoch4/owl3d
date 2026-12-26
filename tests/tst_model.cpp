// SPDX-License-Identifier: BSD-3-Clause

#include <QTest>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <span>
#include <vector>

#include "cubeworld.h"
#include "drawparts.h"
#include "model.h"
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
              .skin = ball()};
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

  // The user's compressor, as the app carries it.
  void theCompressorIsWhole() {
    const QByteArray file = owl3d::bytesOf(":/demo/compressor.mesh");
    const auto model = readModel(std::as_bytes(std::span(file)));
    QVERIFY(model.has_value());
    QCOMPARE(model->indices.size() / 3, std::size_t{79042});
    // The gauge's glass.
    QCOMPARE((model->indices.size() - model->opaque) / 3, std::size_t{256});
    QVERIFY(std::abs(model->reach - 1.6F) < 0.001F);
    for (const char* what : {"color", "normal", "arm"}) {
      QVERIFY(!owl3d::bytesOf(QStringLiteral(":/demo/compressor_%1.ktx2")
                                  .arg(QLatin1StringView(what)))
                   .isEmpty());
    }
    // Its tank is inside, and what is over it isn't.
    QVERIFY(model->skin.outside({0, -0.2F, 0}) < 0);
    QVERIFY(model->skin.outside({0, 1.4F, 0}) > 0);
  }
};

QTEST_MAIN(TestModel)
#include "tst_model.moc"
