// SPDX-License-Identifier: BSD-3-Clause

#include <owl/external/qt/style/stylesettings.h>

#include <QDir>
#include <QImage>
#include <QPointingDevice>
#include <QQmlApplicationEngine>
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

using owl::external::qt::style::StyleSettings;
using owl3d::CubeView;

namespace {

/** How many of the pixels differ, from 0 to 1. */
double difference(const QImage& one, const QImage& other) {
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
      if (most > 12) ++different;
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

  void cleanup() { engine_.reset(); }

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

  // What was chosen is there on the next run.
  void theLooksAreKept() {
    auto* looks = StyleSettings::instance();
    {
      const owl3d::KeptLooks kept;
      looks->setTheme(StyleSettings::ViceCity);
      looks->setGlassTransparency(0.4);
    }
    looks->setTheme(StyleSettings::Dark);
    looks->setGlassTransparency(0.2);
    {
      const owl3d::KeptLooks kept;
      QCOMPARE(looks->theme(), StyleSettings::ViceCity);
      QCOMPARE(looks->glassTransparency(), 0.4);
      looks->setTheme(StyleSettings::Dark);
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

  /** The look, tapped in its menu as a person does. */
  void choose(int look) {
    tap("cubeLook");
    const QByteArray name = "look-" + QByteArray::number(look);
    auto* const menu = window_->findChild<QObject*>("lookMenu");
    QTRY_VERIFY(menu->property("opened").toBool());
    tap(name.constData());
    QTRY_VERIFY(!menu->property("visible").toBool());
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
