// SPDX-License-Identifier: BSD-3-Clause

#include <owl/external/qt/style/stylesettings.h>

#include <QDir>
#include <QImage>
#include <QPointingDevice>
#include <QQmlApplicationEngine>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSettings>
#include <QStandardPaths>
#include <QSurfaceFormat>
#include <QTest>
#include <algorithm>
#include <cstdlib>
#include <memory>

#include "cubeview.h"
#include "keptlooks.h"
#include "quality.h"

using owl::external::qt::style::StyleSettings;
using owl3d::CubeView;
using owl3d::Quality;

namespace {

/** How many of the pixels differ by more than slight, from 0 to 1. */
double difference(const QImage& one, const QImage& other, int slight = 12) {
  if (one.size() != other.size()) return 1;
  int different = 0;
  int looked = 0;
  for (int y = 0; y < one.height(); y += 3) {
    for (int x = 0; x < one.width(); x += 3) {
      const QColor a = one.pixelColor(x, y);
      const QColor b = other.pixelColor(x, y);
      const int most = std::max({std::abs(a.red() - b.red()),
                                 std::abs(a.green() - b.green()),
                                 std::abs(a.blue() - b.blue())});
      if (most > slight) ++different;
      ++looked;
    }
  }
  return static_cast<double>(different) / looked;
}

}  // namespace

// The app as a person uses it: Main.qml on a real OpenGL, the fingers and the
// buttons. $OWL3D_SHOTS keeps the pictures.
class TestScene : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QSettings().clear();
    QCOMPARE(Quality::instance()->percent(), 0U);
    usualQuality();
  }

  void init() {
    engine_ = std::make_unique<QQmlApplicationEngine>();
    engine_->loadFromModule("Owl3d", "Main");
    QCOMPARE(engine_->rootObjects().size(), 1);
    window_ = qobject_cast<QQuickWindow*>(engine_->rootObjects().constFirst());
    QVERIFY(window_ != nullptr);
    QVERIFY(QTest::qWaitForWindowExposed(window_));
    cube_ = window_->findChild<CubeView*>();
    QVERIFY(cube_ != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(cube_->ready() || !cube_->drawn(), 60000);
    if (!cube_->drawn()) QSKIP("no OpenGL ES 3.1 on this screen");
  }

  void cleanup() {
    engine_.reset();
    usualQuality();
  }

  void itDrawsTheCube() {
    const QImage shot = picture("glass");
    // The place behind and the cube in front: many colors, none of them the
    // window's own ground.
    QVERIFY(difference(shot, blank(shot)) > 0.9);
    QTRY_VERIFY(!cube_->driver().isEmpty());
  }

  void aFingerTurnsIt() {
    const QImage before = picture({});
    const QPoint from =
        window_->contentItem()->boundingRect().center().toPoint();
    QTest::touchEvent(window_, finger_.get()).press(0, from, window_);
    for (int step = 1; step <= 8; ++step) {
      QTest::qWait(16);
      QTest::touchEvent(window_, finger_.get())
          .move(0, from + QPoint(step * 12, step * 5), window_);
    }
    QTest::touchEvent(window_, finger_.get())
        .release(0, from + QPoint(96, 40), window_);
    QVERIFY(difference(before, picture("turned")) > 0.02);
  }

  void twoFingersBringItCloser() {
    const QPoint middle =
        window_->contentItem()->boundingRect().center().toPoint();
    const double before = cube_->world().distance();
    const auto apart = [&](int by) { return QPoint(by, 0); };
    QTest::touchEvent(window_, finger_.get())
        .press(0, middle - apart(30), window_)
        .press(1, middle + apart(30), window_);
    for (int by = 40; by <= 120; by += 10) {
      QTest::qWait(16);
      QTest::touchEvent(window_, finger_.get())
          .move(0, middle - apart(by), window_)
          .move(1, middle + apart(by), window_);
    }
    QTest::touchEvent(window_, finger_.get())
        .release(0, middle - apart(120), window_)
        .release(1, middle + apart(120), window_);
    QVERIFY(cube_->world().distance() < before);
  }

  void theButtonChangesThePlace() {
    const QImage before = picture({});
    const bool night = cube_->night();
    tap("cubePlace");
    QCOMPARE(cube_->night(), !night);
    QTRY_VERIFY_WITH_TIMEOUT(cube_->ready(), 60000);
    QTRY_VERIFY_WITH_TIMEOUT(difference(before, picture("other-place")) > 0.5,
                             10000);
  }

  // Every one of them, out of the menu: its pictures are there, and it isn't
  // drawn as the one before.
  void theMenuChangesWhatIsLookedAt_data() {
    QTest::addColumn<int>("look");
    for (int look = 1; look < CubeView::looks().size(); ++look) {
      QTest::addRow("%s", qPrintable(CubeView::looks().at(look))) << look;
    }
  }
  void theMenuChangesWhatIsLookedAt() {
    QFETCH(const int, look);
    QCOMPARE(cube_->look(), 0);
    const QImage before = picture({});
    choose(look);
    QCOMPARE(cube_->look(), look);
    QTest::qWait(300);
    QVERIFY(difference(before, picture(QString("look-%1").arg(look))) > 0.05);
    QVERIFY(cube_->drawn());
  }

  // Each shape, of glass and of brick: another picture than the cube's, and
  // the confetti lands on it.
  void theMenuChangesTheShape_data() {
    QTest::addColumn<int>("shape");
    QTest::addColumn<int>("look");
    for (int shape = 1; shape < CubeView::shapes().size(); ++shape) {
      const QByteArray name = CubeView::shapes().at(shape).toLatin1();
      QTest::newRow(name + " of glass") << shape << 0;
      QTest::newRow(name + " of brick") << shape << lookOf("Old brick");
    }
  }
  void theMenuChangesTheShape() {
    QFETCH(const int, shape);
    QFETCH(const int, look);
    Quality::instance()->setParticles(false);
    if (look != 0) choose(look);
    QTest::qWait(200);
    const QImage before = picture({});
    choose(shape, "shape");
    QCOMPARE(cube_->shape(), shape);
    QTRY_VERIFY(cube_->world().order().behind == 0);
    Quality::instance()->setParticles(true);
    QTest::qWait(300);
    const QImage after = picture(QString("shape-%1-%2").arg(shape).arg(look));
    QVERIFY(difference(before, after) > 0.03);
    QVERIFY(cube_->drawn());
    // Back to the cube, which has its own way of being drawn.
    choose(0, "shape");
    Quality::instance()->setParticles(false);
    QTest::qWait(200);
    QVERIFY(cube_->drawn());
  }

  void aModelHasNoOtherShape() {
    QVERIFY(item("shape")->isVisible());
    choose(lookOf("Lantern"));
    QVERIFY(!item("shape")->isVisible());
    choose(lookOf("Stone"));
    QVERIFY(item("shape")->isVisible());
    cube_->setShape(-1);
    cube_->setShape(static_cast<int>(CubeView::shapes().size()));
    QCOMPARE(cube_->shape(), 0);
  }

  void aLookThatIsNotThereChangesNothing() {
    cube_->setLook(-1);
    cube_->setLook(static_cast<int>(CubeView::looks().size()));
    QCOMPARE(cube_->look(), 0);
  }

  // The settings are Owl.Controls' window: its tabs, its glass and its theme.
  void theSettingsOpenAndBackClosesThem() {
    tap("cubeSettings");
    auto* settings = item("settings");
    QTRY_COMPARE(settings->opacity(), 1.0);
    picture("settings");
    tap("themeLight");
    QCOMPARE(StyleSettings::instance()->theme(), StyleSettings::Light);
    QTest::qWait(400);
    picture("settings-light");
    StyleSettings::instance()->setTheme(StyleSettings::Dark);
    QTest::keyClick(window_, Qt::Key_Back);
    QTRY_VERIFY(!settings->isVisible());
    QVERIFY(window_->isVisible());
  }

  void theTabsShowTheGraphicsAndTheCredits() {
    tap("cubeSettings");
    QTRY_COMPARE(item("settings")->opacity(), 1.0);
    tap("tab-graphics");
    QTRY_VERIFY(item("infoRow-0-0")->isVisible());
    QTest::qWait(300);
    picture("graphics");
    tap("tab-credits");
    QTRY_VERIFY(!item("infoRow-0-0")->isVisible());
    QTest::qWait(300);
    picture("credits");
  }

  // Settings, Graphics: each combo opens, and what is tapped in it is what the
  // compressor is drawn with.
  void theQualityIsChosen_data() {
    QTest::addColumn<QByteArray>("combo");
    QTest::addColumn<int>("which");
    QTest::newRow("no shadows") << QByteArray("shadow") << 0;
    QTest::newRow("coarse shadows") << QByteArray("shadow") << 1;
    QTest::newRow("fine shadows") << QByteArray("shadow") << 4;
    QTest::newRow("no occlusion") << QByteArray("occlusion") << 0;
    QTest::newRow("coarse occlusion") << QByteArray("occlusion") << 1;
    QTest::newRow("no anti-aliasing") << QByteArray("smoothing") << 0;
    QTest::newRow("half the pixels") << QByteArray("resolution") << 4;
  }
  void theQualityIsChosen() {
    QFETCH(const QByteArray, combo);
    QFETCH(const int, which);
    choose(lookOf("Air compressor"));
    still();
    const QImage before = picture({});
    openGraphics();
    QVERIFY(Quality::instance()->property(combo.constData()).toInt() != which);
    pick(combo + "-combo", which);
    QCOMPARE(Quality::instance()->property(combo.constData()).toInt(), which);
    QTest::qWait(300);
    picture("settings-" + QString::fromLatin1(QTest::currentDataTag()));
    closeSettings();
    const QImage after =
        picture("quality-" + QString::fromLatin1(QTest::currentDataTag()));
    // Only shades and edges: few pixels, and a coarse occlusion's a little.
    const double changed = difference(before, after, 2);
    QVERIFY2(changed > 0.0005, qPrintable(QString::number(changed)));
    QVERIFY(cube_->drawn());
  }

  // The user's own file, as the dialog gives it: it is the last of the looks,
  // it says what isn't there until a touch, and it is there to come back to.
  void aFileIsOpenedAndLookedAt() {
    Quality::instance()->setParticles(false);
    const QImage before = picture({});
    tap("openFile");
    QObject* files = nullptr;
    QTRY_VERIFY((files = window_->findChild<QObject*>("files")) != nullptr);
    QTRY_VERIFY(files->property("visible").toBool());
    QMetaObject::invokeMethod(files, "close");
    QTRY_VERIFY(!files->property("visible").toBool());
    const int mine = static_cast<int>(CubeView::looks().size());
    cube_->open(QUrl::fromLocalFile(TEST_DATA "/scene.zip"));
    QVERIFY(cube_->opening());
    QTRY_COMPARE(cube_->look(), mine);
    QVERIFY(!cube_->opening());
    QCOMPARE(cube_->allLooks().last(), "scene");
    QVERIFY(!cube_->shaped());
    QTest::qWait(400);
    auto* notice = find(window_->contentItem(), QLatin1StringView("notice"));
    QVERIFY(notice != nullptr && notice->isVisible());
    QVERIFY(cube_->notice().contains("words"));
    const QImage scene = picture("scene");
    QVERIFY(difference(before, scene) > 0.05);
    QTest::mouseClick(window_, Qt::LeftButton, {}, {180, 600});
    QTRY_VERIFY(!notice->isVisible());
    // Another, and back to it by the menu.
    choose(1);
    QTest::qWait(300);
    QVERIFY(difference(scene, picture({})) > 0.05);
    choose(mine);
    QTest::qWait(300);
    QVERIFY(cube_->settled());
    // One that isn't a scene changes nothing but what it says.
    cube_->open(QUrl::fromLocalFile(TEST_DATA "/make_scene.py"));
    QTRY_VERIFY(!cube_->opening());
    QCOMPARE(cube_->look(), mine);
    QVERIFY(!cube_->notice().isEmpty());
  }

  // With fewer of the pixels, everything is where it was, only less sharp.
  void fewerPixelsAreTheSamePicture_data() {
    QTest::addColumn<int>("look");
    QTest::newRow("glass") << 0;
    QTest::newRow("brick") << lookOf("Old brick");
    QTest::newRow("compressor") << lookOf("Air compressor");
  }
  void fewerPixelsAreTheSamePicture() {
    QFETCH(const int, look);
    if (look != 0) choose(look);
    still();
    const QString name = QString::number(look);
    const QImage whole = picture("whole-" + name);
    Quality::instance()->setPercent(50);
    const QImage half = picture("half-" + name);
    QVERIFY(difference(whole, half, 2) > 0.001);
    const auto small = [](const QImage& of) {
      return of.scaled(of.size() / 8, Qt::IgnoreAspectRatio,
                       Qt::SmoothTransformation);
    };
    const double moved = difference(small(whole), small(half), 24);
    QVERIFY2(moved < 0.01, qPrintable(QString::number(moved)));
    // And whole again, as it was.
    Quality::instance()->setPercent(100);
    QCOMPARE(difference(whole, picture({}), 2), 0.0);
  }

  void aComboClosesAndChangesNothingWithATapOutside() {
    openGraphics();
    const int before = Quality::instance()->shadow();
    tap("shadow-combo");
    QTRY_VERIFY(
        find(window_->contentItem(), QLatin1StringView("shadow-combo-4")));
    QTest::qWait(300);
    picture("combo-open");
    QTest::mouseClick(window_, Qt::LeftButton, {}, {180, 790});
    QTRY_VERIFY(
        !find(window_->contentItem(), QLatin1StringView("shadow-combo-4")));
    QCOMPARE(Quality::instance()->shadow(), before);
    QVERIFY(item("settings")->isVisible());
    // The row's text opens it as well, and the next combo's list is its own.
    tap("occlusion-label");
    QTRY_VERIFY(
        find(window_->contentItem(), QLatin1StringView("occlusion-combo-0")));
  }

  void theParticlesCanGo_data() {
    QTest::addColumn<int>("look");
    QTest::newRow("glass") << 0;
    QTest::newRow("compressor") << lookOf("Air compressor");
    QTest::newRow("brick") << lookOf("Old brick");
  }
  void theParticlesCanGo() {
    QFETCH(const int, look);
    if (look != 0) choose(look);
    openGraphics();
    tap("particlesToggle");
    QVERIFY(!Quality::instance()->particles());
    closeSettings();
    still();
    const QImage without = picture("no-particles-" + QString::number(look));
    // Nothing else moves: the same picture a while later.
    QTest::qWait(300);
    QVERIFY(difference(without, picture({})) < 0.0005);
    Quality::instance()->setParticles(true);
    QTest::qWait(100);
    QVERIFY(difference(without, picture({})) > 0.005);
  }

  void theQualityOffersWhatTheGpuHas() {
    auto* const quality = Quality::instance();
    QTRY_VERIFY(!cube_->driver().isEmpty());
    openGraphics();
    const auto shown = [this] {
      return item("smoothing-combo")->property("displayText").toString();
    };
    QCOMPARE(shown(), "MSAA 4×");
    // The list changes, and the choice doesn't: in Android's emulator the
    // combo went back to its first name (2026-12-26).
    quality->setMostSamples(8);
    QCOMPARE(quality->smoothingNames().size(), 4);
    QCOMPARE(shown(), "MSAA 4×");
    quality->setSamples(8);
    QCOMPARE(shown(), "MSAA 8×");
    // Less than what was chosen: the most there is, and the choice is kept.
    quality->setMostSamples(4);
    QCOMPARE(quality->smoothingNames().size(), 3);
    QCOMPARE(shown(), "MSAA 4×");
    QCOMPARE(quality->samples(), 8U);
    quality->setMostSamples(1);
    QCOMPARE(quality->smoothingNames(), QStringList{"Off"});
    QCOMPARE(shown(), "Off");
    quality->setMostSamples(8);
    QCOMPARE(shown(), "MSAA 8×");
    quality->setShadow(-1);
    quality->setShadow(5);
    quality->setShadowSide(777);
    QCOMPARE(quality->shadowSide(), 1024U);
  }

  // What was chosen is there on the next run.
  void theLooksAreKept() {
    auto* looks = StyleSettings::instance();
    auto* quality = Quality::instance();
    {
      const owl3d::KeptLooks kept;
      looks->setTheme(StyleSettings::ViceCity);
      looks->setGlassTransparency(0.4);
      quality->setParticles(false);
      quality->setShadowSide(2048);
      quality->setOcclusionSide(0);
      quality->setSamples(1);
      quality->setPercent(70);
    }
    looks->setTheme(StyleSettings::Dark);
    looks->setGlassTransparency(0.2);
    usualQuality();
    {
      const owl3d::KeptLooks kept;
      QCOMPARE(looks->theme(), StyleSettings::ViceCity);
      QCOMPARE(looks->glassTransparency(), 0.4);
      QVERIFY(!quality->particles());
      QCOMPARE(quality->shadowSide(), 2048U);
      QCOMPARE(quality->occlusionSide(), 0U);
      QCOMPARE(quality->samples(), 1U);
      QCOMPARE(quality->percent(), 70U);
      looks->setTheme(StyleSettings::Dark);
      usualQuality();
    }
  }

 private:
  static QImage blank(const QImage& like) {
    QImage image(like.size(), QImage::Format_RGB32);
    image.fill(QColor(0x12, 0x12, 0x12));
    return image;
  }

  QImage picture(const QString& name) {
    const QImage shot = window_->grabWindow();
    const QString folder = qEnvironmentVariable("OWL3D_SHOTS");
    if (!folder.isEmpty() && !name.isEmpty()) {
      QDir().mkpath(folder);
      shot.save(folder + '/' + name + ".png");
    }
    return shot;
  }

  /** The item of that name, by the tree on the screen: a list's delegates
   * are nobody's QObject children. */
  static QQuickItem* find(QQuickItem* from, QLatin1StringView name) {
    if (from->objectName() == name) return from;
    for (QQuickItem* const child : from->childItems()) {
      if (QQuickItem* const found = find(child, name)) return found;
    }
    return nullptr;
  }

  QQuickItem* item(const char* name) {
    QQuickItem* const found =
        find(window_->contentItem(), QLatin1StringView(name));
    if (found == nullptr) qFatal("no %s", name);
    return found;
  }

  /** What the app starts with. */
  static void usualQuality() {
    auto* const quality = Quality::instance();
    quality->setParticles(true);
    quality->setShadowSide(1024);
    quality->setOcclusionSide(2048);
    quality->setMostSamples(4);
    quality->setSamples(4);
    // By itself it goes by how fast this machine is: the pictures wouldn't be
    // the same twice.
    quality->setPercent(100);
  }

  /** The world stops: two pictures of it differ by how they are drawn. */
  void still() {
    auto* const time = window_->findChild<QObject*>("cubeTime");
    QVERIFY(time != nullptr);
    // Not setProperty(), which leaves the binding there.
    QVERIFY(QQmlProperty(time, "running").write(false));
    QTest::qWait(200);
  }

  void openGraphics() {
    tap("cubeSettings");
    QTRY_COMPARE(item("settings")->opacity(), 1.0);
    tap("tab-graphics");
    QTRY_VERIFY(item("shadow-combo")->isVisible());
    QTest::qWait(300);
  }

  void closeSettings() {
    QTest::keyClick(window_, Qt::Key_Back);
    QTRY_VERIFY(!item("settings")->isVisible());
    QTest::qWait(200);
  }

  /** A combo's choice, tapped in its list as a person does. */
  void pick(const QByteArray& combo, int which) {
    tap(combo.constData());
    const QByteArray name = combo + "-" + QByteArray::number(which);
    QTRY_VERIFY(find(window_->contentItem(), QLatin1StringView(name)));
    QTest::qWait(300);  // It stopped opening.
    tap(name.constData());
    QTRY_VERIFY(!find(window_->contentItem(), QLatin1StringView(name)));
  }

  /** A name in the menu of button (look, shape), tapped as a person does. */
  void choose(int which, const QByteArray& button = "look") {
    tap(button.constData());
    const QByteArray name = button + "-" + QByteArray::number(which);
    auto* const menu =
        window_->findChild<QObject*>(QString::fromLatin1(button) + "-menu");
    QVERIFY(menu != nullptr);
    QTRY_VERIFY(menu->property("opened").toBool());
    // One further down than the window goes: scrolled to.
    auto* const list = menu->property("contentItem").value<QObject*>();
    constexpr int kContain = 4;
    QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                      Q_ARG(int, which), Q_ARG(int, kContain)));
    tap(name.constData());
    QTRY_VERIFY(!menu->property("visible").toBool());
    QTRY_VERIFY(cube_->settled());
  }

  /** Where a name is in the menu of what to look at. */
  static int lookOf(const char* name) {
    return static_cast<int>(CubeView::looks().indexOf(QLatin1StringView(name)));
  }

  void tap(const char* name) {
    QQuickItem* const target = item(name);
    const QPoint at =
        target->mapToScene(target->boundingRect().center()).toPoint();
    QTest::mouseClick(window_, Qt::LeftButton, {}, at);
  }

  std::unique_ptr<QPointingDevice> finger_{QTest::createTouchDevice()};
  std::unique_ptr<QQmlApplicationEngine> engine_;
  QQuickWindow* window_ = nullptr;
  CubeView* cube_ = nullptr;
};

int main(int argc, char* argv[]) {
  QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
  QSurfaceFormat format = QSurfaceFormat::defaultFormat();
  format.setRenderableType(QSurfaceFormat::OpenGLES);
  format.setVersion(3, 2);
  QSurfaceFormat::setDefaultFormat(format);
  const QGuiApplication app(argc, argv);
  QGuiApplication::setOrganizationName("Rocha");
  QGuiApplication::setApplicationName("Owl 3D test");
  QGuiApplication::setApplicationVersion("test");
  QQuickStyle::setStyle("Material");
  TestScene test;
  return QTest::qExec(&test, argc, argv);
}

#include "tst_scene.moc"
