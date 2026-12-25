// SPDX-License-Identifier: BSD-3-Clause

#include "pictures.h"

#include <QImage>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <utility>

namespace owl3d {

namespace {

/** The same channel of four neighbors. */
using Four = std::array<std::uint8_t, 4>;

/** The border goes on past the end: an odd side has no last neighbor. */
const Picture::Texel& at(const Picture& picture, std::uint32_t x,
                         std::uint32_t y) {
  return picture
      .texels[(std::size_t{std::min(y, picture.height - 1)} * picture.width) +
              std::min(x, picture.width - 1)];
}

constexpr std::uint8_t mean(const Four& four) {
  return static_cast<std::uint8_t>((four[0] + four[1] + four[2] + four[3] + 2) /
                                   4);
}
static_assert(mean({0, 0, 255, 255}) == 128);

/** Squaring is close to sRGB's curve, and needs no pow(). */
std::uint8_t meanLight(const Four& four) {
  float sum = 0;
  for (const std::uint8_t value : four) {
    sum += static_cast<float>(value) * static_cast<float>(value);
  }
  return static_cast<std::uint8_t>(std::lround(std::sqrt(sum / 4)));
}

}  // namespace

Picture halved(const Picture& from, Kind kind) {
  Picture to{.width = std::max(from.width / 2, 1U),
             .height = std::max(from.height / 2, 1U),
             .texels = {}};
  to.texels.reserve(std::size_t{to.width} * to.height);
  auto* const average = kind == Kind::kColor ? &meanLight : &mean;
  for (std::uint32_t y = 0; y < to.height; ++y) {
    for (std::uint32_t x = 0; x < to.width; ++x) {
      const std::array four{
          at(from, 2 * x, 2 * y), at(from, (2 * x) + 1, 2 * y),
          at(from, 2 * x, (2 * y) + 1), at(from, (2 * x) + 1, (2 * y) + 1)};
      Picture::Texel& texel = to.texels.emplace_back();
      for (std::size_t channel = 0; channel < texel.size(); ++channel) {
        texel[channel] = average({four[0][channel], four[1][channel],
                                  four[2][channel], four[3][channel]});
      }
    }
  }
  return to;
}

Pyramid pyramidOf(const QString& file, Kind kind) {
  const QImage image = QImage(file).convertToFormat(QImage::Format_RGBA8888);
  if (image.isNull()) return {};
  Pyramid levels;
  Picture& whole = levels.emplace_back(
      Picture{.width = static_cast<std::uint32_t>(image.width()),
              .height = static_cast<std::uint32_t>(image.height()),
              .texels = {}});
  whole.texels.resize(std::size_t{whole.width} * whole.height);
  // Four bytes a pixel: QImage leaves no gap between the rows.
  std::ranges::copy(
      std::as_bytes(std::span(image.constBits(),
                              static_cast<std::size_t>(image.sizeInBytes()))),
      std::as_writable_bytes(std::span(whole.texels)).begin());
  while (levels.back().width > 1 || levels.back().height > 1) {
    // Made before it moves in: growing the vector would move its source.
    Picture next = halved(levels.back(), kind);
    levels.push_back(std::move(next));
  }
  return levels;
}

}  // namespace owl3d
