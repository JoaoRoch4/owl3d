// SPDX-License-Identifier: BSD-3-Clause

#ifndef APPTABS_H
#define APPTABS_H

#include <owl/external/qt/controls/tabs.h>
#include <qqmlregistration.h>

namespace owl3d {

/** The settings' tabs: the looks, the graphics, the credits. */
class AppTabs : public owl::external::qt::controls::Tabs {
  Q_OBJECT
  QML_ELEMENT

 public:
  explicit AppTabs(QObject* parent = nullptr);

 protected:
  QList<owl::external::qt::controls::TabEntry> entriesNow() const override;
};

}  // namespace owl3d

#endif  // APPTABS_H
