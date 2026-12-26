// SPDX-License-Identifier: BSD-3-Clause

#include "keptlooks.h"

#include <owl/external/qt/style/stylesettings.h>

#include <QSettings>
#include <QString>

#include "quality.h"

namespace owl3d {

using owl::external::qt::style::StyleSettings;

namespace {

constexpr auto kTheme = "looks/theme";
constexpr auto kGlass = "looks/glass";
constexpr auto kLight = "looks/glassLight";
constexpr auto kTransparency = "looks/glassTransparency";
constexpr auto kParticles = "quality/particles";
constexpr auto kShadows = "quality/shadowSide";
constexpr auto kOcclusion = "quality/occlusionSide";
constexpr auto kSamples = "quality/samples";
constexpr auto kPercent = "quality/percent";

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

  Quality* quality = Quality::instance();
  quality->setParticles(kept.value(kParticles, quality->particles()).toBool());
  quality->setShadowSide(kept.value(kShadows, quality->shadowSide()).toUInt());
  quality->setOcclusionSide(
      kept.value(kOcclusion, quality->occlusionSide()).toUInt());
  quality->setSamples(kept.value(kSamples, quality->samples()).toUInt());
  quality->setPercent(kept.value(kPercent, quality->percent()).toUInt());
  connect(quality, &Quality::changed, this, &KeptLooks::saveQuality);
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

void KeptLooks::saveQuality() {
  const Quality* quality = Quality::instance();
  writer_.post([particles = quality->particles(),
                shadows = quality->shadowSide(),
                occlusion = quality->occlusionSide(),
                samples = quality->samples(), percent = quality->percent()] {
    QSettings kept;
    kept.setValue(kParticles, particles);
    kept.setValue(kShadows, shadows);
    kept.setValue(kOcclusion, occlusion);
    kept.setValue(kSamples, samples);
    kept.setValue(kPercent, percent);
  });
}

}  // namespace owl3d
