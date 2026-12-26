// SPDX-License-Identifier: BSD-3-Clause

#ifndef SOLID_H
#define SOLID_H

#include <owl/attributes.h>

#include <QVector3D>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace owl3d {

/**
 * A model's skin, for the confetti to land on: how far each point of a grid
 * around it is from the skin, negative inside. Baked with the model
 * (tools/assets), in its own space; CubeWorld turns it.
 */
class Solid {
 public:
  struct Grid {
    std::array<std::uint32_t, 3> size{}; /**< Points along x, y and z. */
    QVector3D first;                     /**< Where the first of them is. */
    float cell = 0;                      /**< From one to the next. */
    std::vector<float> away;             /**< By z, then y, then x. */
  };

  /** grid has at least two points a side, and all its distances. */
  explicit Solid(Grid grid);

  /** How far at is from the skin; past the grid, at most that far. */
  [[nodiscard]] float outside(QVector3D at) const;
  /** The way out from there. */
  [[nodiscard]] QVector3D outward(QVector3D at) const;

  [[nodiscard]] const Grid& grid() const OWL_LIFETIMEBOUND { return grid_; }

 private:
  /** The distance at a point within the grid, between its eight neighbors'. */
  [[nodiscard]] float between(QVector3D at) const;
  [[nodiscard]] QVector3D within(QVector3D at) const;

  Grid grid_;
};

}  // namespace owl3d

#endif  // SOLID_H
