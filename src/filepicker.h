// SPDX-License-Identifier: BSD-3-Clause

#ifndef FILEPICKER_H
#define FILEPICKER_H

#include <qqmlregistration.h>

#include <QObject>
#include <QPointer>
#include <QUrl>

namespace owl3d {

/**
 * The system's own window to choose a file. On Android, its documents' one,
 * straight: QtQuick.Dialogs asks for the same, but brings 14 MB to the APK,
 * four styles of controls among them. Elsewhere it is QtQuick.Dialogs', which
 * no .qml here may import: what packs the APK reads them all.
 *
 * It shows every file: Android wouldn't know which are .owl3 or .blend.
 */
class FilePicker : public QObject {
  Q_OBJECT
  QML_ELEMENT

 public:
  using QObject::QObject;

  Q_INVOKABLE void ask();

 signals:
  /** A file:, or on Android a content:, which can be read from now on. */
  void picked(const QUrl& file);

 private slots:
  void accepted();

 private:
  QPointer<QObject> dialog_; /**< QtQuick.Dialogs', once it was asked for. */
};

}  // namespace owl3d

#endif  // FILEPICKER_H
