// SPDX-License-Identifier: BSD-3-Clause

#include <owl/model/scene.h>
#include <zlib.h>

#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>
#include <algorithm>
#include <bit>
#include <memory>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include "scenefile.h"

using owl3d::Exhibit;
using owl3d::Model;
using owl3d::openFile;

namespace {

const QString kZip = QStringLiteral(TEST_DATA "/scene.zip");

void write(const QString& path, const QByteArray& bytes) {
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
  QCOMPARE(file.write(bytes), bytes.size());
}

QByteArray read(const QString& path) {
  QFile file(path);
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QByteArray bytesOf(const owl::model::Scene& scene) {
  const auto bytes = scene.bytes();
  QByteArray made(static_cast<qsizetype>(bytes.size()), Qt::Uninitialized);
  std::ranges::copy(bytes, std::as_writable_bytes(std::span(made)).begin());
  return made;
}

/** A .zip as large ones are, every number in its 64-bit place. */
QByteArray zip64Of(
    const std::vector<std::pair<QByteArray, QByteArray>>& files) {
  QByteArray made;
  QByteArray list;
  QDataStream to(&made, QIODevice::WriteOnly);
  QDataStream central(&list, QIODevice::WriteOnly);
  for (QDataStream* one : {&to, &central}) {
    one->setByteOrder(QDataStream::LittleEndian);
  }
  constexpr quint32 kElsewhere = 0xffffffff;
  for (const auto& [name, bytes] : files) {
    const auto crc = static_cast<quint32>(
        crc32(0, std::bit_cast<const Bytef*>(bytes.constData()),
              static_cast<uInt>(bytes.size())));
    const auto size = static_cast<quint64>(bytes.size());
    const auto letters = static_cast<quint16>(name.size());
    const auto at = static_cast<quint64>(made.size());
    to << quint32{0x04034b50} << quint16{45} << quint16{0} << quint16{0}
       << quint32{0} << crc << kElsewhere << kElsewhere << letters
       << quint16{20};
    to.writeRawData(name.constData(), letters);
    to << quint16{1} << quint16{16} << size << size;
    to.writeRawData(bytes.constData(), static_cast<int>(size));
    central << quint32{0x02014b50} << quint16{45} << quint16{45} << quint16{0}
            << quint16{0} << quint32{0} << crc << kElsewhere << kElsewhere
            << letters << quint16{28} << quint16{0} << quint16{0} << quint16{0}
            << quint32{0} << kElsewhere;
    central.writeRawData(name.constData(), letters);
    central << quint16{1} << quint16{24} << size << size << at;
  }
  const auto start = static_cast<quint64>(made.size());
  const auto count = static_cast<quint64>(files.size());
  to.writeRawData(list.constData(), static_cast<int>(list.size()));
  const auto end = static_cast<quint64>(made.size());
  to << quint32{0x06064b50} << quint64{44} << quint16{45} << quint16{45}
     << quint32{0} << quint32{0} << count << count
     << static_cast<quint64>(list.size()) << start;
  to << quint32{0x07064b50} << quint32{0} << end << quint32{1};
  to << quint32{0x06054b50} << quint16{0} << quint16{0} << quint16{0xffff}
     << quint16{0xffff} << kElsewhere << kElsewhere << quint16{0};
  return made;
}

std::shared_ptr<const Exhibit> exhibitOf(const owl3d::OpenedResult& opened) {
  if (!opened) return nullptr;
  const auto* exhibit =
      std::get_if<std::shared_ptr<const Exhibit>>(&opened->body);
  return exhibit != nullptr ? *exhibit : nullptr;
}

}  // namespace

// The user's own files (openFile()): what is in scene.zip, make_scene.py says.
class TestSceneFile : public QObject {
  Q_OBJECT

 private slots:
  void aZippedBlendIsWholeWithItsPictures() {
    const auto opened = openFile(kZip);
    QVERIFY2(opened, qPrintable(opened ? QString() : opened.error()));
    QCOMPARE(opened->name, "scene");
    const auto exhibit = exhibitOf(opened);
    QVERIFY(exhibit);
    const auto& scene = exhibit->scene;
    QCOMPARE(scene.things.size(), 3U);
    QCOMPARE(scene.triangles(), 542U);
    QCOMPARE(scene.eyes.size(), 1U);
    // The ball's color, and its roughness.
    QCOMPARE(scene.textures.size(), 2U);
    for (const auto& texture : scene.textures) QCOMPARE(texture.width, 32U);
    const auto glass = std::ranges::find(scene.skins, std::string("glass"),
                                         &owl::model::Skin::name);
    QVERIFY(glass != scene.skins.end());
    QVERIFY(glass->see_through);
    // Only the text isn't there, and it says so.
    QCOMPARE(opened->lacks, QStringList{"words: text"});
  }

  void itIsAsLargeAsAModelAndInTheMiddle() {
    const auto exhibit = exhibitOf(openFile(kZip));
    QVERIFY(exhibit);
    const auto box = exhibit->scene.box();
    QVERIFY(box);
    const auto low = exhibit->placed.point(box->low);
    const auto high = exhibit->placed.point(box->high);
    // 6 units wide, made 3.2.
    QVERIFY(std::abs(high.x - low.x - 3.2F) < 1e-3F);
    QVERIFY(length(low + high) < 1e-3F);
    // The confetti lands on the box and the ball, and falls between them.
    const float scale = 3.2F / 6;
    const auto away = [&](float x, float y, float z) {
      return exhibit->skin.outside(exhibit->placed.point({x, y, z}));
    };
    QVERIFY(away(-2, 1, 0) < 0);
    QVERIFY(away(2, 1, 0) < 0);
    QVERIFY(std::abs(away(-2, 2.3F, 0) - (0.3F * scale)) < 0.03F);
    QVERIFY(away(0, 1, 0) > 0.1F);
  }

  // As Poly Haven's: zip64, with nothing packed. Qt's reader gave up on it.
  void aZip64IsReadToo() {
    const QTemporaryDir folder;
    unzip(folder.path());
    std::vector<std::pair<QByteArray, QByteArray>> files;
    for (const char* const name :
         {"scene.blend", "textures/checks.png", "textures/rough.jpg"}) {
      files.emplace_back(name, read(folder.filePath(name)));
    }
    const QString path = folder.filePath("large.zip");
    write(path, zip64Of(files));
    const auto opened = openFile(path);
    QVERIFY2(opened, qPrintable(opened ? QString() : opened.error()));
    QCOMPARE(exhibitOf(opened)->scene.textures.size(), 2U);
    // A bit of a picture that isn't as it was packed: only that is gone.
    QByteArray bad = zip64Of(files);
    const qsizetype at = bad.indexOf(files.at(1).second) + 100;
    bad[at] = static_cast<char>(bad.at(at) ^ 1);
    write(path, bad);
    const auto other = openFile(path);
    QVERIFY(exhibitOf(other));
    QCOMPARE(exhibitOf(other)->scene.textures.size(), 1U);
    QCOMPARE(other->lacks.size(), 2);
  }

  void aBlendInItsFolderFindsItsPictures() {
    const QTemporaryDir folder;
    unzip(folder.path());
    const auto opened = openFile(folder.filePath("scene.blend"));
    const auto exhibit = exhibitOf(opened);
    QVERIFY(exhibit);
    QCOMPARE(exhibit->scene.textures.size(), 2U);
    // Without them, plain colors, and it says which.
    QVERIFY(QDir(folder.filePath("textures")).removeRecursively());
    const auto bare = openFile(folder.filePath("scene.blend"));
    QVERIFY(exhibitOf(bare));
    QCOMPARE(exhibitOf(bare)->scene.textures.size(), 0U);
    QCOMPARE(bare->lacks.size(), 3);
  }

  void itsOwl3IsTheSameScene() {
    const auto exhibit = exhibitOf(openFile(kZip));
    QVERIFY(exhibit);
    const QTemporaryDir folder;
    const QString path = folder.filePath("mine.owl3");
    write(path, bytesOf(exhibit->scene));
    const auto opened = openFile(path);
    QVERIFY(exhibitOf(opened));
    QCOMPARE(opened->name, "mine");
    QVERIFY(opened->lacks.isEmpty());
    QCOMPARE(exhibitOf(opened)->scene.things.size(), 3U);
  }

  void aModelIsStillAModel() {
    const auto opened = openFile(":/demo/lantern.owl3");
    QVERIFY(opened);
    QVERIFY(std::holds_alternative<std::shared_ptr<const Model>>(opened->body));
  }

  // Never a crash, always a reason.
  void whatIsNoSceneIsRefused_data() {
    QTest::addColumn<QByteArray>("bytes");
    const QByteArray zip = read(kZip);
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("a text") << QByteArray("hello");
    QTest::newRow("half a zip") << zip.first(zip.size() / 2);
    QTest::newRow("a zip's start") << QByteArray("PK\x03\x04");
    QTest::newRow("an OWL3 cut short") << QByteArray("OWL3\x02\0\0\0\x09", 9);
    QTest::newRow("an empty scene") << bytesOf({});
  }
  void whatIsNoSceneIsRefused() {
    QFETCH(const QByteArray, bytes);
    const QTemporaryDir folder;
    write(folder.filePath("what"), bytes);
    const auto opened = openFile(folder.filePath("what"));
    QVERIFY(!opened);
    QVERIFY(!opened.error().isEmpty());
  }
  void whatIsNotThereIsRefused() { QVERIFY(!openFile("/nowhere/at/all.owl3")); }

 private:
  static void unzip(const QString& folder) {
    QProcess python;
    python.start("python3", {"-m", "zipfile", "-e", kZip, folder});
    QVERIFY(python.waitForFinished());
    QCOMPARE(python.exitCode(), 0);
  }
};

QTEST_GUILESS_MAIN(TestSceneFile)
#include "tst_scenefile.moc"
