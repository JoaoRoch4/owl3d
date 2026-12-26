// SPDX-License-Identifier: BSD-3-Clause

#include <QDir>
#include <QGuiApplication>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QString>
#include <QStringList>
#include <QSurfaceFormat>
#include <QTranslator>
#include <QUrl>
#include <array>

#include "cubeview.h"
#include "keptlooks.h"

// Owl 3D: one cube, drawn with OpenGL ES inside a Qt Quick window
// (CubeView). The rest is Main.qml, on the owl-stl's Owl.Style and
// Owl.Controls.
int main(int argc, char* argv[]) {
  // Before the first window: the API is chosen once.
  QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
  QSurfaceFormat format = QSurfaceFormat::defaultFormat();
  format.setRenderableType(QSurfaceFormat::OpenGLES);
  // What the shaders need; a driver gives the newest it has from there.
  format.setVersion(3, 1);
  QSurfaceFormat::setDefaultFormat(format);

  const QGuiApplication app(argc, argv);
  QGuiApplication::setOrganizationName(QStringLiteral("Rocha"));
  QGuiApplication::setApplicationName(QStringLiteral("Owl 3D"));
  QGuiApplication::setApplicationVersion(QStringLiteral(OWL3D_VERSION));
  QQuickStyle::setStyle(QStringLiteral("Material"));

  // The app's words and the library's.
  std::array<QTranslator, 2> translators;
  constexpr std::array kWords{"owl3d", "owlui"};
  for (std::size_t i = 0; i < kWords.size(); ++i) {
    if (translators.at(i).load(QLocale(), QString::fromLatin1(kWords.at(i)),
                               QStringLiteral("_"), QStringLiteral(":/i18n"))) {
      QGuiApplication::installTranslator(&translators.at(i));
    }
  }

  const owl3d::KeptLooks looks;
  QQmlApplicationEngine engine;
  QObject::connect(
      &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
      [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
  engine.loadFromModule("Owl3d", "Main");
  // On a computer: owl3d <a .owl3, a .blend or a .zip with one>.
  const QStringList given = QGuiApplication::arguments();
  if (given.size() > 1 && !engine.rootObjects().isEmpty()) {
    if (auto* view =
            engine.rootObjects().constFirst()->findChild<owl3d::CubeView*>()) {
      view->open(QUrl::fromUserInput(given.at(1), QDir::currentPath()));
    }
  }
  return QGuiApplication::exec();
}
