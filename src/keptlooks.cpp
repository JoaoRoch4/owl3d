// SPDX-License-Identifier: BSD-3-Clause

#include "keptlooks.h"

#include <owl/external/qt/style/stylesettings.h>

#include <QSettings>
#include <QString>

namespace owl3d {

using owl::external::qt::style::StyleSettings;

namespace {

constexpr auto kTheme = "looks/theme";
constexpr auto kGlass = "looks/glass";
constexpr auto kLight = "looks/glassLight";
constexpr auto kTransparency = "looks/glassTransparency";

}  // namespace

KeptLooks::KeptLooks(QObject* parent) : QObject(parent) {
  StyleSettings* looks = StyleSettings::instance();
  const QSettings kept;
  looks->setTheme(static_cast<StyleSettings::Theme>(
      kept.value(kTheme, looks->theme()).toInt()));
  looks->setGlass(kept.value(kGlass, looks->glass()).toBool());
  looks->setGlassLight(kept.value(kLight, looks->glassLight()).toBool());
  looks->setGlassTransparency(
      kept.value(kTransparency, looks->glassTransparency()).toDouble());
  connect(looks, &StyleSettings::changed, this, &KeptLooks::save);
}

void KeptLooks::save() {
  const StyleSettings* looks = StyleSettings::instance();
  writer_.post([theme = static_cast<int>(looks->theme()),
                glass = looks->glass(), light = looks->glassLight(),
                transparency = looks->glassTransparency()] {
    QSettings kept;
    kept.setValue(kTheme, theme);
    kept.setValue(kGlass, glass);
    kept.setValue(kLight, light);
    kept.setValue(kTransparency, transparency);
  });
}

}  // namespace owl3d
