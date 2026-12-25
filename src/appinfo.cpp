// SPDX-License-Identifier: BSD-3-Clause

#include "appinfo.h"

#include <QCoreApplication>
#include <QSysInfo>
#include <QtVersion>

namespace owl3d {

using owl::external::qt::controls::InfoRow;
using owl::external::qt::controls::InfoSection;

AppInfo::AppInfo(QObject* parent) : Info(parent) { refresh(); }

void AppInfo::setDriver(const QString& driver) {
  if (driver == driver_) return;
  driver_ = driver;
  emit driverChanged();
  refresh();
}

QList<InfoSection> AppInfo::gather(const QUrl& /*url*/) {
  const auto row = [](const QString& label, const QString& value) {
    InfoRow row;
    row.label = label;
    row.value = value;
    return row;
  };
  InfoSection app;
  app.title = tr("App");
  app.rows = {
      row(tr("Version"), QCoreApplication::applicationVersion()),
      row(QStringLiteral("Qt"), QString::fromLatin1(qVersion())),
      row(tr("System"), QSysInfo::prettyProductName() + QStringLiteral(", ") +
                            QSysInfo::currentCpuArchitecture())};
  if (driver_.isEmpty()) return {app};
  InfoSection graphics;
  graphics.title = tr("Graphics");
  graphics.rows = {row(QStringLiteral("GPU"), driver_.section(u'\n', 0, 0)),
                   row(QStringLiteral("OpenGL ES"), driver_.section(u'\n', 1))};
  return {graphics, app};
}

}  // namespace owl3d

#include "moc_appinfo.cpp"  // IWYU pragma: keep
