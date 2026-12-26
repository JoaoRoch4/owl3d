// SPDX-License-Identifier: BSD-3-Clause

#include "filepicker.h"

#include <QtGlobal>

#ifdef Q_OS_ANDROID
#include <QtCore/private/qandroidextras_p.h>

#include <QCoreApplication>
#include <QJniObject>
#include <QMetaObject>
#else
#include <QDebug>
#include <QQmlComponent>
#include <QQmlEngine>
#endif

namespace owl3d {

#ifdef Q_OS_ANDROID

void FilePicker::ask() {
  const auto text = [](const char* value) {
    return QJniObject::fromString(QLatin1StringView(value));
  };
  constexpr const char* kOneText =
      "(Ljava/lang/String;)Landroid/content/Intent;";
  QJniObject intent(
      "android/content/Intent", "(Ljava/lang/String;)V",
      text("android.intent.action.OPEN_DOCUMENT").object<jstring>());
  intent.callObjectMethod(
      "addCategory", kOneText,
      text("android.intent.category.OPENABLE").object<jstring>());
  intent.callObjectMethod("setType", kOneText, text("*/*").object<jstring>());
  constexpr int kRequest = 0x0313;
  QtAndroidPrivate::startActivity(
      intent, kRequest,
      [self = QPointer(this)](int, int result, const QJniObject& data) {
        constexpr int kOk = -1;  // Activity.RESULT_OK
        if (result != kOk || !data.isValid()) return;
        const QString file =
            data.callObjectMethod("getData", "()Landroid/net/Uri;").toString();
        // Android's thread, and self is the app's.
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [self, file] {
              if (self && !file.isEmpty()) emit self->picked(QUrl(file));
            },
            Qt::QueuedConnection);
      });
}

#else

void FilePicker::ask() {
  if (!dialog_) {
    QQmlComponent component(qmlEngine(this));
    component.setData("import QtQuick.Dialogs\nFileDialog {}", QUrl());
    dialog_ = component.create();
    if (!dialog_) {
      qWarning().noquote() << "owl3d: no window to choose a file:"
                           << component.errorString();
      return;
    }
    dialog_->setParent(this);
    dialog_->setObjectName(QStringLiteral("files"));
    dialog_->setProperty("title", tr("A .owl3, a .blend, or a .zip with one"));
    connect(dialog_, SIGNAL(accepted()), this, SLOT(accepted()));
  }
  QMetaObject::invokeMethod(dialog_, "open");
}

#endif

void FilePicker::accepted() {
  emit picked(dialog_->property("selectedFile").toUrl());
}

}  // namespace owl3d

#include "moc_filepicker.cpp"  // IWYU pragma: keep
