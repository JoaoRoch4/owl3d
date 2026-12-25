// SPDX-License-Identifier: BSD-3-Clause

#include <QPointF>
#include <QQuaternion>
#include <QTest>
#include <QVector3D>
#include <algorithm>
#include <cmath>
#include <cstddef>

#include "cubeworld.h"

using owl3d::CubeWorld;

namespace {

constexpr float kFrame = 1.0F / 60;

void pass(CubeWorld& world, float seconds) {
  for (float gone = 0; gone < seconds; gone += kFrame) world.step(kFrame);
}

/** Where the point that faced the eye is now. */
QVector3D front(const CubeWorld& world) {
  return world.turned().rotatedVector({0, 0, 1});
}

/** Whether the way between two points goes well into the cube. */
bool crosses(const CubeWorld& world, QVector3D from, QVector3D to) {
  const QQuaternion back = world.turned().inverted();
  for (int i = 0; i <= 400; ++i) {
    const QVector3D at = from + (to - from) * (static_cast<float>(i) / 400);
    if (CubeWorld::outside(back.rotatedVector(at)) < -0.02F) return true;
  }
  return false;
}

}  // namespace

// The OpenGL ES demo's cube and confetti (the user, 2026-12-24: "um cubo que
// dá para girar com o touch, com a pinça ele vai para mais perto ou para
// mais longe … um confete também caindo no cubo"), with no GPU.
class TestCubeWorld : public QObject {
  Q_OBJECT

 private slots:
  void theSkinGoesWithTheFinger_data() {
    QTest::addColumn<QPointF>("by");
    QTest::newRow("right") << QPointF(60, 0);
    QTest::newRow("left") << QPointF(-60, 0);
    QTest::newRow("up") << QPointF(0, -60);
    QTest::newRow("down") << QPointF(0, 60);
  }
  void theSkinGoesWithTheFinger() {
    QFETCH(const QPointF, by);
    CubeWorld world(1);
    world.grab();
    const QVector3D before = front(world);
    for (int i = 0; i < 10; ++i) {
      world.turnBy(by / 10);
      world.step(kFrame);
    }
    const QVector3D moved = front(world) - before;
    QCOMPARE_GT(moved.x() * by.x() - moved.y() * by.y(), 0);
    // And no other way: a drag across doesn't tip it.
    QCOMPARE_GT(moved.length(), 0.1F);
    if (by.y() == 0) QVERIFY(std::abs(moved.x()) > std::abs(moved.y()));
    if (by.x() == 0) QVERIFY(std::abs(moved.x()) < 1e-3F);
  }

  void letGoItGoesOnAndSlowsDown() {
    CubeWorld world(1);
    world.grab();
    for (int i = 0; i < 20; ++i) {
      world.turnBy({12, 0});
      world.step(kFrame);
    }
    world.letGo();
    world.step(kFrame);
    const float thrown = world.spin().length();
    QCOMPARE_GT(thrown, 2.0F);
    pass(world, 1);
    QCOMPARE_LT(world.spin().length(), thrown * 0.6F);
    QCOMPARE_GT(world.spin().length(), 0);
    pass(world, 10);
    QCOMPARE(world.spin().length(), 0);
  }

  void aFingerThatStoppedThrowsNothing() {
    CubeWorld world(1);
    world.grab();
    for (int i = 0; i < 20; ++i) {
      world.turnBy({12, 0});
      world.step(kFrame);
    }
    pass(world, 0.5F);
    world.letGo();
    world.step(kFrame);
    QCOMPARE_LT(world.spin().length(), 0.05F);
  }

  void aPinchComesCloserAndGoesAway() {
    CubeWorld world(1);
    const float before = world.distance();
    world.pinchBy(1.25, 0);
    QCOMPARE(world.distance(), before / 1.25F);
    world.pinchBy(0.5, 0);
    QCOMPARE(world.distance(), before / 1.25F / 0.5F);
    for (int i = 0; i < 50; ++i) world.pinchBy(1.5, 0);
    QCOMPARE(world.distance(), CubeWorld::kNearest);
    for (int i = 0; i < 50; ++i) world.pinchBy(0.5, 0);
    QCOMPARE(world.distance(), CubeWorld::kFurthest);
    world.pinchBy(0, 0);
    QCOMPARE(world.distance(), CubeWorld::kFurthest);
  }

  void twoFingersRollIt() {
    CubeWorld world(1);
    world.grab();
    const QVector3D top = world.turned().rotatedVector({0, 1, 0});
    world.pinchBy(1, 30);
    world.step(kFrame);
    // Clockwise on the screen: the top goes right.
    QCOMPARE_GT(world.turned().rotatedVector({0, 1, 0}).x() - top.x(), 0.3F);
  }

  void theConfettiLandsAndStays() {
    CubeWorld world(3);
    // Level, and still.
    world.grab();
    int most = 0;
    for (int i = 0; i < 60 * 15; ++i) {
      world.step(kFrame);
      const QQuaternion back = world.turned().inverted();
      int lying = 0;
      for (const CubeWorld::Piece& piece : world.pieces()) {
        QCOMPARE_GT(CubeWorld::outside(back.rotatedVector(piece.at)), -1e-3F);
        lying += piece.lying && piece.at.y() > 0.9F ? 1 : 0;
      }
      most = std::max(most, lying);
    }
    QCOMPARE_GT(most, 15);
    // Flat on the top, not on edge.
    for (const CubeWorld::Piece& piece : world.pieces()) {
      if (!piece.lying || piece.lain < 1 || piece.at.y() < 1) continue;
      if (std::abs(piece.at.x()) > 0.8F || std::abs(piece.at.z()) > 0.8F) {
        continue;
      }
      QCOMPARE_GT(std::abs(piece.turn.rotatedVector({0, 0, 1}).y()), 0.99F);
    }
  }

  void leaningTheCubeShedsIt() {
    CubeWorld world(3);
    world.grab();
    pass(world, 12);
    const auto resting = [&] {
      return std::ranges::count_if(world.pieces(),
                                   [](const CubeWorld::Piece& piece) {
                                     return piece.lying && piece.lain > 0.5F;
                                   });
    };
    const auto before = resting();
    QCOMPARE_GT(before, 5);
    // Half a turn, over two seconds: its top goes under.
    for (int i = 0; i < 120; ++i) {
      world.pinchBy(1, 1.5);
      world.step(kFrame);
    }
    QCOMPARE_LT(resting(), before);
    for (const CubeWorld::Piece& piece : world.pieces()) {
      QVERIFY(!(piece.lying && piece.at.y() < -1.0F));
    }
  }

  void whatLiesOnItTurnsWithIt() {
    CubeWorld world(3);
    world.grab();
    pass(world, 12);
    std::size_t which = CubeWorld::kPieces;
    for (std::size_t i = 0; i < CubeWorld::kPieces; ++i) {
      const CubeWorld::Piece& piece = world.pieces()[i];
      if (piece.lain > 0.5F && piece.stay - piece.lain > 3 &&
          std::hypot(piece.at.x(), piece.at.z()) > 0.4F &&
          std::hypot(piece.at.x(), piece.at.z()) < 0.8F) {
        which = i;
      }
    }
    QCOMPARE_LT(which, CubeWorld::kPieces);
    const auto within = [&] {
      return world.turned().inverted().rotatedVector(world.pieces()[which].at);
    };
    const QVector3D before = within();
    // Slowly about the cube's own axis, a quarter of a turn in all.
    for (int i = 0; i < 120; ++i) {
      world.turnBy({1.2, 0});
      world.step(kFrame);
    }
    QCOMPARE_GT((world.pieces()[which].at - before).length(), 0.1F);
    QCOMPARE_LT((within() - before).length(), 0.12F);
  }

  // No depth buffer: the order is what hides a piece or shows it.
  void theOrderHidesWhatIsBehind() {
    CubeWorld world(5);
    world.pinchBy(1.3, 25);
    for (int turn = 0; turn < 6; ++turn) {
      world.grab();
      world.turnBy({50, 30});
      pass(world, 2);
      const CubeWorld::Order order = world.order();
      QCOMPARE_GT(order.behind, 0);
      QCOMPARE_LT(order.behind, CubeWorld::kPieces);
      const QVector3D eye = world.eye();
      float before = 1e9F;
      for (std::size_t i = 0; i < order.pieces.size(); ++i) {
        const QVector3D at = world.pieces()[order.pieces[i]].at;
        const float away = (at - eye).length();
        if (i == order.behind) before = 1e9F;
        QCOMPARE_LE(away, before + 1e-4F);
        before = away;
        if (i < order.behind) {
          QVERIFY(!crosses(world, at, at + (at - eye).normalized() * 6));
        } else {
          QVERIFY(!crosses(world, eye, at));
        }
      }
    }
  }

  void anAbsenceIsAMoment() {
    CubeWorld world(1);
    const QQuaternion before = world.turned();
    world.step(3600);
    QCOMPARE_LT(
        QQuaternion::rotationTo(before.rotatedVector({0, 0, 1}), front(world))
            .toEulerAngles()
            .length(),
        5);
    world.step(-1);
    world.step(0);
  }
};

QTEST_APPLESS_MAIN(TestCubeWorld)
#include "tst_cubeworld.moc"
