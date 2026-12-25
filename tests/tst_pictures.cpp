// SPDX-License-Identifier: BSD-3-Clause

#include <QImage>
#include <QTemporaryDir>
#include <QTest>

#include "pictures.h"

using owl3d::halved;
using owl3d::Kind;
using owl3d::Picture;
using owl3d::Pyramid;
using owl3d::pyramidOf;

// The textures' smaller levels.
class TestPictures : public QObject {
  Q_OBJECT

 private slots:
  // Half black and half white is half the light in a color, and the middle in
  // a number.
  void aColorKeepsItsLight() {
    const Picture two{.width = 2,
                      .height = 2,
                      .texels = {{0, 0, 0, 255},
                                 {255, 255, 255, 255},
                                 {0, 0, 0, 255},
                                 {255, 255, 255, 255}}};
    QCOMPARE(halved(two, Kind::kColor).texels.at(0)[0], 180);
    QCOMPARE(halved(two, Kind::kNumbers).texels.at(0)[0], 128);
    QCOMPARE(halved(two, Kind::kColor).texels.at(0)[3], 255);
  }

  void anOddSideRoundsDown() {
    const Picture three{.width = 3,
                        .height = 1,
                        .texels = {{4, 0, 0, 0}, {8, 0, 0, 0}, {99, 0, 0, 0}}};
    const Picture one = halved(three, Kind::kNumbers);
    QCOMPARE(one.width, 1U);
    QCOMPARE(one.height, 1U);
    QCOMPARE(one.texels.at(0)[0], 6);
  }

  void theLevelsGoDownToOneTexel() {
    const QTemporaryDir dir;
    QImage image(8, 2, QImage::Format_RGB888);
    image.fill(Qt::red);
    const QString file = dir.filePath("red.png");
    QVERIFY(image.save(file));
    const Pyramid levels = pyramidOf(file, Kind::kColor);
    QCOMPARE(levels.size(), 4U);
    QCOMPARE(levels.at(1).width, 4U);
    QCOMPARE(levels.at(1).height, 1U);
    QCOMPARE(levels.back().texels.size(), 1U);
    QCOMPARE(levels.back().texels.at(0), (Picture::Texel{255, 0, 0, 255}));
  }

  void aMissingFileIsEmpty() {
    QVERIFY(pyramidOf("no such file", Kind::kColor).empty());
  }
};

QTEST_MAIN(TestPictures)
#include "tst_pictures.moc"
