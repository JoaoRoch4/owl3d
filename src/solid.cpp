// SPDX-License-Identifier: BSD-3-Clause

#include "solid.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace owl3d {

Solid::Solid(Grid grid) : grid_(std::move(grid)) {
  Q_ASSERT(std::ranges::min(grid_.size) >= 2);
  Q_ASSERT(grid_.away.size() ==
           std::size_t{grid_.size[0]} * grid_.size[1] * grid_.size[2]);
}

QVector3D Solid::within(QVector3D at) const {
  for (int axis = 0; axis < 3; ++axis) {
    const float first = grid_.first[axis];
    const float last =
        first +
        grid_.cell * static_cast<float>(
                         grid_.size.at(static_cast<std::size_t>(axis)) - 1);
    at[axis] = std::clamp(at[axis], first, last);
  }
  return at;
}

float Solid::between(QVector3D at) const {
  std::array<std::size_t, 3> low{};
  std::array<float, 3> part{};
  for (std::size_t axis = 0; axis < 3; ++axis) {
    const auto i = static_cast<int>(axis);
    const float place = (at[i] - grid_.first[i]) / grid_.cell;
    // The last point has no next one: its cell is the one before.
    const float cell = std::clamp(std::floor(place), 0.0F,
                                  static_cast<float>(grid_.size.at(axis) - 2));
    low.at(axis) = static_cast<std::size_t>(cell);
    part.at(axis) = place - cell;
  }
  const std::size_t row = grid_.size[0];
  const std::size_t layer = row * grid_.size[1];
  const std::size_t base = (low[2] * layer) + (low[1] * row) + low[0];
  const auto along_x = [&](std::size_t from) {
    return std::lerp(grid_.away[from], grid_.away[from + 1], part[0]);
  };
  const auto along_y = [&](std::size_t from) {
    return std::lerp(along_x(from), along_x(from + row), part[1]);
  };
  return std::lerp(along_y(base), along_y(base + layer), part[2]);
}

float Solid::outside(QVector3D at) const {
  const QVector3D inner = within(at);
  return between(inner) + (at - inner).length();
}

QVector3D Solid::outward(QVector3D at) const {
  // Past the grid, the way from it; within, where the distance grows most.
  const QVector3D inner = within(at);
  if (const QVector3D past = at - inner; past.lengthSquared() > 1e-8F) {
    return past.normalized();
  }
  QVector3D uphill;
  for (int axis = 0; axis < 3; ++axis) {
    QVector3D step;
    step[axis] = grid_.cell / 2;
    uphill[axis] = between(within(at + step)) - between(within(at - step));
  }
  // Deep inside, or halfway between two walls, no way is better: up.
  return uphill.lengthSquared() > 1e-10F ? uphill.normalized()
                                         : QVector3D(0, 1, 0);
}

}  // namespace owl3d
