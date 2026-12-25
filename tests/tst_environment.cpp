// SPDX-License-Identifier: BSD-3-Clause

#include <QByteArray>
#include <QFile>
#include <QIODevice>
#include <QString>
#include <QTest>
#include <QVector3D>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <span>
#include <vector>

#include "environment.h"

using owl3d::Environment;
using owl3d::LightPicture;
using owl3d::readHdr;

namespace {

std::span<const std::byte> bytesOf(const QByteArray& file) {
  return std::as_bytes(
      std::span(file.constData(), static_cast<std::size_t>(file.size())));
}

QByteArray head(const char* size) {
  return QByteArray("#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n") + size + "\n";
}

/** A place with the same light everywhere. */
LightPicture even(QVector3D light, int width = 64) {
  return {
      .width = width,
      .height = width / 2,
      .texels = std::vector<QVector3D>(
          static_cast<std::size_t>(width) * static_cast<std::size_t>(width / 2),
          light)};
}

/** The light a level's texel holds, as the shaders read it. */
QVector3D lightAt(const Environment::Level& level, QVector3D to) {
  const auto pi = std::numbers::pi_v<float>;
  const float u = 0.5F + (0.25F * std::atan2(to.x(), -to.z()) / pi);
  const float v = std::acos(to.y()) / pi;
  const auto texel = [](float at, int size) {
    return std::min(static_cast<std::size_t>(at * static_cast<float>(size)),
                    static_cast<std::size_t>(size - 1));
  };
  const std::size_t x = texel(u, level.width);
  const std::size_t y = texel(v, level.height);
  const std::size_t at = 4 * ((y * static_cast<std::size_t>(level.width)) + x);
  const auto channel = [&](std::size_t i) {
    return static_cast<float>(std::to_integer<int>(level.bytes[at + i])) / 255;
  };
  const QVector3D root =
      QVector3D(channel(0), channel(1), channel(2)) * channel(3);
  return root * root * Environment::kBrightest;
}

}  // namespace

// The light of a place from its HDRI (the user, 2026-12-25: "faz um suporte
// a HDRI").
class TestEnvironment : public QObject {
  Q_OBJECT

 private slots:
  void readsFlatRows() {
    // Two texels a row: 0.5 0.25 0; nothing. 2 1 0.5; black.
    QByteArray file = head("-Y 2 +X 2");
    file += QByteArray::fromHex(
        "80400080"
        "00000000"
        "80402082"
        "00000000");
    const auto picture = readHdr(bytesOf(file));
    QVERIFY(picture);
    QCOMPARE(picture->width, 2);
    QCOMPARE(picture->height, 2);
    QCOMPARE(picture->at(0, 0), QVector3D(0.5F, 0.25F, 0));
    QCOMPARE(picture->at(1, 0), QVector3D());
    QCOMPARE(picture->at(0, 1), QVector3D(2, 1, 0.5F));
  }

  void readsRuns() {
    // One row of eight: a run of red, green told one by one, no blue.
    QByteArray file = head("-Y 1 +X 8");
    file += QByteArray::fromHex(
        "02020008"
        "8880"
        "080010203040506070"
        "8800"
        "8881");
    const auto picture = readHdr(bytesOf(file));
    QVERIFY(picture);
    QCOMPARE(picture->at(0, 0), QVector3D(1, 0, 0));
    QCOMPARE(picture->at(4, 0), QVector3D(1, 0.5F, 0));
  }

  void refusesWhatIsBroken_data() {
    QTest::addColumn<QByteArray>("file");
    const QByteArray texel = QByteArray::fromHex("80808080");
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("another format") << QByteArray("v/1\x01 not this");
    QTest::newRow("no size") << head("") + texel;
    QTest::newRow("upside down") << head("+Y 1 +X 1") + texel;
    QTest::newRow("too large") << head("-Y 99999 +X 99999") + texel;
    QTest::newRow("cut short") << head("-Y 2 +X 1") + texel;
    QTest::newRow("a run too long") << head("-Y 1 +X 8") + QByteArray::fromHex(
                                                               "02020008"
                                                               "8980");
    QTest::newRow("a run of none") << head("-Y 1 +X 8") + QByteArray::fromHex(
                                                              "02020008"
                                                              "0000");
    QTest::newRow("cut in a run") << head("-Y 1 +X 8") + QByteArray::fromHex(
                                                             "02020008"
                                                             "8880"
                                                             "05");
  }
  void refusesWhatIsBroken() {
    QFETCH(const QByteArray, file);
    QVERIFY(!readHdr(bytesOf(file)));
  }

  // Even light: a white wall sends back all of it, whichever way it faces,
  // and so does every mirror.
  void evenLightIsEven() {
    const auto place = Environment::of(even({0.4F, 0.2F, 0.1F}), 1);
    QVERIFY(place);
    QCOMPARE(place->sunlight, QVector3D());
    const QVector3D ahead = place->wallFacing({0, 0, -1});
    QVERIFY(std::abs((0.2126F * ahead.x()) + (0.7152F * ahead.y()) +
                     (0.0722F * ahead.z()) - 1) < 0.02F);
    QVERIFY(std::abs((ahead.x() / ahead.y()) - 2) < 0.01F);
    for (const QVector3D way :
         {QVector3D(0, 1, 0), QVector3D(0, -1, 0), QVector3D(0.6F, 0, 0.8F)}) {
      QVERIFY((place->wallFacing(way) - ahead).length() < 0.02F);
      for (const Environment::Level& level : place->levels) {
        QVERIFY((lightAt(level, way) - ahead).length() < 0.05F);
      }
    }
  }

  void theLevelsAreAPyramid() {
    const auto place = Environment::of(even({1, 1, 1}), 1);
    QVERIFY(place);
    int width = 2 * Environment::kAcross;
    int height = Environment::kAcross / 2;
    for (const Environment::Level& level : place->levels) {
      QCOMPARE(level.width, width);
      QCOMPARE(level.height, height);
      QCOMPARE(level.bytes.size(), static_cast<std::size_t>(width) *
                                       static_cast<std::size_t>(height) * 4);
      width /= 2;
      height /= 2;
    }
  }

  // The sun, wherever it is in the picture, lights the cube's front, and is
  // no firefly in the blurred pictures.
  void theSunBecomesALamp_data() {
    QTest::addColumn<int>("column");
    QTest::newRow("left") << 10;
    QTest::newRow("ahead") << 64;
    QTest::newRow("right") << 120;
  }
  void theSunBecomesALamp() {
    QFETCH(const int, column);
    LightPicture picture = even({0.1F, 0.2F, 0.4F}, 128);
    constexpr int kRow = 20;  // 28 degrees up.
    picture.texels[(kRow * 128) + static_cast<std::size_t>(column)] = {
        9000, 6000, 3000};
    const auto place = Environment::of(picture, 2);
    QVERIFY(place);
    QVERIFY(std::abs(place->to_sun.length() - 1) < 1e-3F);
    const float up = Environment::direction(0, kRow + 0.5F, 128, 64).y();
    QVERIFY(std::abs(place->to_sun.y() - up) < 0.01F);
    // To the right, and on the eye's side.
    QVERIFY(place->to_sun.x() > 0.4F);
    QVERIFY(place->to_sun.z() > 0.3F);
    QVERIFY(place->sunlight.x() > place->sunlight.z() * 2);
    // Facing it, a wall is as bright as asked.
    const QVector3D wall = place->sunlight + place->wallFacing(place->to_sun);
    QVERIFY(std::abs((0.2126F * wall.x()) + (0.7152F * wall.y()) +
                     (0.0722F * wall.z()) - 2) < 0.02F);
    // The bright spot of the sharpest level is where the sun is.
    QVERIFY(lightAt(place->levels[0], place->to_sun).x() >
            lightAt(place->levels[0], -place->to_sun).x() * 2);
  }

  void refusesNoPlace() {
    QVERIFY(!Environment::of({}, 1));
    QVERIFY(!Environment::of(even({0, 0, 0}), 1));
    LightPicture square = even({1, 1, 1});
    square.width = square.height;
    QVERIFY(!Environment::of(square, 1));
  }

  // The app's two.
  void thePlacesAreRead_data() {
    QTest::addColumn<QString>("name");
    QTest::newRow("day") << QStringLiteral("simons_town_rocks.hdr");
    QTest::newRow("night") << QStringLiteral("golden_bay.hdr");
  }
  void thePlacesAreRead() {
    QFETCH(const QString, name);
    QFile file(QStringLiteral(DEMO_TEXTURES "/") + name);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray whole = file.readAll();
    const auto picture = readHdr(bytesOf(whole));
    QVERIFY(picture);
    QCOMPARE(picture->width, 1024);
    const auto place = Environment::of(*picture, 1);
    QVERIFY(place);
    // Each has a lamp of its own: the sun, the street's.
    QVERIFY(place->sunlight.length() > 0.1F);
    QVERIFY(place->to_sun.y() > 0.1F);
  }
};

QTEST_APPLESS_MAIN(TestEnvironment)
#include "tst_environment.moc"
