// SPDX-License-Identifier: BSD-3-Clause

#include "apptabs.h"

namespace owl3d {

AppTabs::AppTabs(QObject* parent) : Tabs(parent) { refresh(); }

QList<owl::external::qt::controls::TabEntry> AppTabs::entriesNow() const {
  return {
      {.key = QStringLiteral("appearance"),
       .title = tr("Appearance"),
       .icon = {}},
      {.key = QStringLiteral("graphics"), .title = tr("Graphics"), .icon = {}},
      {.key = QStringLiteral("credits"), .title = tr("Credits"), .icon = {}}};
}

}  // namespace owl3d

#include "moc_apptabs.cpp"  // IWYU pragma: keep
