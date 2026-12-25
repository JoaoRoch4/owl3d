// SPDX-License-Identifier: BSD-3-Clause

#ifndef APPINFO_H
#define APPINFO_H

#include <owl/external/qt/controls/info.h>
#include <qqmlregistration.h>

#include <QString>

namespace owl3d {

/** What draws the cube: the app, Qt, the GPU and its OpenGL ES. */
class AppInfo : public owl::external::qt::controls::Info {
  Q_OBJECT
  QML_ELEMENT
  /** CubeView's: the GPU's name and its OpenGL ES, a line each. */
  Q_PROPERTY(
      QString driver READ driver WRITE setDriver NOTIFY driverChanged FINAL)

 public:
  explicit AppInfo(QObject* parent = nullptr);

  QString driver() const { return driver_; }
  void setDriver(const QString& driver);

 signals:
  void driverChanged();

 protected:
  QList<owl::external::qt::controls::InfoSection> gather(
      const QUrl& url) override;

 private:
  QString driver_;
};

}  // namespace owl3d

#endif  // APPINFO_H
