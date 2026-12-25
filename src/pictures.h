// SPDX-License-Identifier: BSD-3-Clause

#ifndef PICTURES_H
#define PICTURES_H

#include <QString>
#include <array>
#include <cstdint>
#include <vector>

namespace owl3d {

/** One size of a picture: RGBA8, the first row on top. */
struct Picture {
  using Texel = std::array<std::uint8_t, 4>;

  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::vector<Texel> texels;
};

/**
 * A picture and its smaller levels, the largest first, down to 1x1. Without
 * them a cube smaller than the picture would skip texels, and the stone would
 * sparkle as it turns.
 */
using Pyramid = std::vector<Picture>;

/** What a picture's numbers are: it decides how four become one. */
enum class Kind : std::uint8_t {
  kColor,   /**< sRGB: the light adds up, not its code. */
  kNumbers, /**< Directions, roughness: their mean. */
};

/** A level of half the size, rounded down as OpenGL counts them. */
Picture halved(const Picture& from, Kind kind);

/** The file's picture and its levels; empty if it can't be read. */
Pyramid pyramidOf(const QString& file, Kind kind);

}  // namespace owl3d

#endif  // PICTURES_H
