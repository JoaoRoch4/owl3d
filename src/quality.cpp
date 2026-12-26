// SPDX-License-Identifier: BSD-3-Clause

#include "quality.h"

#include <QJSEngine>
#include <QString>
#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <span>

namespace owl3d {

namespace {

// What each combo offers, from none of it up. The phone's 4096 is 128 MB.
constexpr std::array<std::uint32_t, 5> kShadowSides{0, 512, 1024, 2048, 4096};
/** It is baked in the textures, so a coarse one is no faster; from 256 up the
 * eye tells them no more (measured on 2026-12-26). */
constexpr std::array<std::uint32_t, 5> kOcclusionSides{0, 64, 128, 512, 2048};
constexpr std::array<std::uint32_t, 4> kSamples{1, 2, 4, 8};
/** The first by itself: as many as come in time. */
constexpr std::array<std::uint32_t, 5> kPercents{0, 100, 85, 70, 50};
/** Every OpenGL ES 3 has them. */
constexpr std::uint32_t kSureSamples = 4;

/** Where value is among choices; choices' size if it isn't there. */
template <std::size_t N>
constexpr int placeOf(const std::array<std::uint32_t, N>& choices,
                      std::uint32_t value) {
  return static_cast<int>(std::ranges::find(choices, value) - choices.begin());
}
static_assert(placeOf(kSamples, 8) == 3 && placeOf(kSamples, 3) == 4);

template <std::size_t N>
std::uint32_t at(const std::array<std::uint32_t, N>& choices, int which) {
  return choices.at(static_cast<std::size_t>(which));
}

/** The first by its own name, then each of the others as name has it. */
QStringList namesOf(std::span<const std::uint32_t> choices, const QString& name,
                    const QString& first = Quality::tr("Off")) {
  QStringList names{first};
  std::ranges::transform(
      choices.subspan(1), std::back_inserter(names),
      [&](std::uint32_t choice) { return name.arg(choice); });
  return names;
}

}  // namespace

Quality::Quality()
    : shadow_(placeOf(kShadowSides, 1024)),
      occlusion_(placeOf(kOcclusionSides, 2048)),
      smoothing_(placeOf(kSamples, 4)),
      most_samples_(kSureSamples) {}

Quality* Quality::instance() {
  static Quality quality;
  return &quality;
}

Quality* Quality::create(QQmlEngine* /*qml*/, QJSEngine* /*js*/) {
  QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
  return instance();
}

void Quality::choose(int& kept, int which, qsizetype choices) {
  if (which == kept || which < 0 || which >= choices) return;
  kept = which;
  emit changed();
}

void Quality::setParticles(bool particles) {
  if (particles == particles_) return;
  particles_ = particles;
  emit changed();
}

QStringList Quality::shadowNames() {
  return namesOf(kShadowSides, QStringLiteral("%1"));
}

void Quality::setShadow(int which) {
  choose(shadow_, which, std::ssize(kShadowSides));
}

std::uint32_t Quality::shadowSide() const { return at(kShadowSides, shadow_); }

void Quality::setShadowSide(std::uint32_t side) {
  setShadow(placeOf(kShadowSides, side));
}

QStringList Quality::occlusionNames() {
  return namesOf(kOcclusionSides, QStringLiteral("%1"));
}

void Quality::setOcclusion(int which) {
  choose(occlusion_, which, std::ssize(kOcclusionSides));
}

std::uint32_t Quality::occlusionSide() const {
  return at(kOcclusionSides, occlusion_);
}

void Quality::setOcclusionSide(std::uint32_t side) {
  setOcclusion(placeOf(kOcclusionSides, side));
}

QStringList Quality::smoothingNames() const {
  const auto offered = static_cast<std::size_t>(std::ranges::count_if(
      kSamples,
      [this](std::uint32_t samples) { return samples <= most_samples_; }));
  return namesOf(std::span(kSamples).first(offered),
                 QStringLiteral("MSAA %1×"));
}

int Quality::smoothing() const {
  // One chosen before the GPU was known: the most it has.
  return std::min(smoothing_, static_cast<int>(smoothingNames().size()) - 1);
}

void Quality::setSmoothing(int which) {
  choose(smoothing_, which, std::ssize(kSamples));
}

std::uint32_t Quality::samples() const { return at(kSamples, smoothing_); }

void Quality::setSamples(std::uint32_t samples) {
  setSmoothing(placeOf(kSamples, samples));
}

QStringList Quality::resolutionNames() {
  return namesOf(kPercents, QStringLiteral("%1%"), tr("Automatic"));
}

void Quality::setResolution(int which) {
  choose(resolution_, which, std::ssize(kPercents));
}

std::uint32_t Quality::percent() const { return at(kPercents, resolution_); }

void Quality::setPercent(std::uint32_t percent) {
  setResolution(placeOf(kPercents, percent));
}

void Quality::setMostSamples(std::uint32_t most) {
  if (most == most_samples_) return;
  most_samples_ = std::max(most, 1U);
  emit changed();
}

}  // namespace owl3d

#include "moc_quality.cpp"  // IWYU pragma: keep
