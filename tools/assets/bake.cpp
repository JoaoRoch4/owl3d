// SPDX-License-Identifier: BSD-3-Clause

#include "bake.h"

#include <QQuaternion>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include <limits>
#include <numbers>
#include <thread>
#include <utility>

namespace {

constexpr float kFar = std::numeric_limits<float>::max();
constexpr std::uint32_t kLeaf = 4;
constexpr float kPi = std::numbers::pi_v<float>;

/** work(i) for each i under count, on all the cores. */
void onAllCores(std::size_t count,
                const std::function<void(std::size_t)>& work) {
  std::atomic<std::size_t> next = 0;
  std::vector<std::jthread> threads;
  for (unsigned i = 0; i < std::max(1U, std::thread::hardware_concurrency());
       ++i) {
    threads.emplace_back([&] {
      for (std::size_t mine = next++; mine < count; mine = next++) work(mine);
    });
  }
}

/** count ways all over the sphere, evenly (Fibonacci's spiral). */
std::vector<QVector3D> waysAround(int count) {
  const float golden = kPi * (3 - std::sqrt(5.0F));
  std::vector<QVector3D> ways;
  for (int i = 0; i < count; ++i) {
    const float y =
        1 - (2 * (static_cast<float>(i) + 0.5F) / static_cast<float>(count));
    const float flat = std::sqrt(1 - (y * y));
    const float turn = golden * static_cast<float>(i);
    ways.emplace_back(flat * std::cos(turn), y, flat * std::sin(turn));
  }
  return ways;
}

/** at's nearest point of the triangle (Ericson, Real-Time Collision
 * Detection, 5.1.5). */
QVector3D nearestOn(const Tree::Triangle& triangle, QVector3D at) {
  const auto dot = &QVector3D::dotProduct;
  const auto [a, b, c] = triangle;
  const QVector3D ab = b - a;
  const QVector3D ac = c - a;
  const float d1 = dot(ab, at - a);
  const float d2 = dot(ac, at - a);
  if (d1 <= 0 && d2 <= 0) return a;
  const float d3 = dot(ab, at - b);
  const float d4 = dot(ac, at - b);
  if (d3 >= 0 && d4 <= d3) return b;
  const float vc = (d1 * d4) - (d3 * d2);
  if (vc <= 0 && d1 >= 0 && d3 <= 0) return a + (ab * (d1 / (d1 - d3)));
  const float d5 = dot(ab, at - c);
  const float d6 = dot(ac, at - c);
  if (d6 >= 0 && d5 <= d6) return c;
  const float vb = (d5 * d2) - (d1 * d6);
  if (vb <= 0 && d2 >= 0 && d6 <= 0) return a + (ac * (d2 / (d2 - d6)));
  const float va = (d3 * d6) - (d5 * d4);
  if (va <= 0 && d4 >= d3 && d5 >= d6) {
    return b + ((c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6))));
  }
  const float whole = va + vb + vc;
  return whole == 0 ? a : a + (ab * (vb / whole)) + (ac * (vc / whole));
}

float toBox(QVector3D at, QVector3D low, QVector3D high) {
  float sum = 0;
  for (int axis = 0; axis < 3; ++axis) {
    const float past =
        std::max({low[axis] - at[axis], at[axis] - high[axis], 0.0F});
    sum += past * past;
  }
  return std::sqrt(sum);
}

/** Where the ray enters the box; kFar if it misses it. over: 1 / way. */
float enters(QVector3D from, QVector3D over, QVector3D low, QVector3D high) {
  float in = 0;
  float out = kFar;
  for (int axis = 0; axis < 3; ++axis) {
    const float one = (low[axis] - from[axis]) * over[axis];
    const float other = (high[axis] - from[axis]) * over[axis];
    in = std::max(in, std::min(one, other));
    out = std::min(out, std::max(one, other));
  }
  return in <= out ? in : kFar;
}

}  // namespace

Tree::Tree(std::vector<Triangle> triangles) : triangles_(std::move(triangles)) {
  split(0, static_cast<std::uint32_t>(triangles_.size()));
}

void Tree::split(std::uint32_t start, std::uint32_t count) {
  const std::span mine = std::span(triangles_).subspan(start, count);
  const auto middle = [](const Triangle& t) { return t[0] + t[1] + t[2]; };
  Node node{.low = {kFar, kFar, kFar}, .high = {-kFar, -kFar, -kFar}};
  QVector3D low = node.low;
  QVector3D high = node.high;
  for (const Triangle& triangle : mine) {
    for (int axis = 0; axis < 3; ++axis) {
      for (const QVector3D& corner : triangle) {
        node.low[axis] = std::min(node.low[axis], corner[axis]);
        node.high[axis] = std::max(node.high[axis], corner[axis]);
      }
      low[axis] = std::min(low[axis], middle(triangle)[axis]);
      high[axis] = std::max(high[axis], middle(triangle)[axis]);
    }
  }
  node.start = start;
  node.count = count;
  const std::size_t here = nodes_.size();
  nodes_.push_back(node);
  if (count <= kLeaf) return;
  // Halves, across the longest side.
  const QVector3D wide = high - low;
  int axis = wide.y() > wide.x() ? 1 : 0;
  if (wide.z() > wide[axis]) axis = 2;
  const std::uint32_t half = count / 2;
  std::ranges::nth_element(mine, mine.begin() + half, {},
                           [&](const Triangle& t) { return middle(t)[axis]; });
  split(start, half);
  nodes_[here].start = static_cast<std::uint32_t>(nodes_.size());
  nodes_[here].count = 0;
  split(start + half, count - half);
}

float Tree::distance(QVector3D at) const {
  float best = kFar;
  std::array<std::uint32_t, 64> waiting{};
  std::size_t size = 1;
  while (size > 0) {
    const std::uint32_t here = waiting.at(--size);
    const Node& node = nodes_[here];
    if (toBox(at, node.low, node.high) >= best) continue;
    for (std::uint32_t i = 0; i < node.count; ++i) {
      best = std::min(
          best, (at - nearestOn(triangles_[node.start + i], at)).length());
    }
    if (node.count > 0) continue;
    // The nearer child first: most of the other is then too far.
    std::array children{here + 1, node.start};
    const auto away = [&](std::uint32_t child) {
      return toBox(at, nodes_[child].low, nodes_[child].high);
    };
    if (away(children[0]) < away(children[1]))
      std::swap(children[0], children[1]);
    for (const std::uint32_t child : children) waiting.at(size++) = child;
  }
  return best;
}

std::optional<Tree::Hit> Tree::first(QVector3D from, QVector3D way,
                                     float most) const {
  const auto over = [](float x) { return 1 / (x == 0 ? 1e-20F : x); };
  const QVector3D inverse{over(way.x()), over(way.y()), over(way.z())};
  std::optional<Hit> best;
  float far = most;
  std::array<std::uint32_t, 64> waiting{};
  std::size_t size = 1;
  while (size > 0) {
    const std::uint32_t here = waiting.at(--size);
    const Node& node = nodes_[here];
    if (enters(from, inverse, node.low, node.high) >= far) continue;
    if (node.count == 0) {
      waiting.at(size++) = node.start;
      waiting.at(size++) = here + 1;
      continue;
    }
    for (std::uint32_t i = 0; i < node.count; ++i) {
      // Möller and Trumbore's.
      const auto& [a, b, c] = triangles_[node.start + i];
      const QVector3D ab = b - a;
      const QVector3D ac = c - a;
      const QVector3D p = QVector3D::crossProduct(way, ac);
      const float facing = QVector3D::dotProduct(ab, p);
      if (std::abs(facing) < 1e-12F) continue;
      const QVector3D s = (from - a) / facing;
      const float u = QVector3D::dotProduct(s, p);
      const QVector3D q = QVector3D::crossProduct(s, ab);
      const float v = QVector3D::dotProduct(way, q);
      const float t = QVector3D::dotProduct(ac, q);
      if (u < 0 || v < 0 || u + v > 1 || t <= 0 || t >= far) continue;
      far = t;
      best = Hit{.far = t, .back = facing < 0};
    }
  }
  return best;
}

std::vector<Tree::Triangle> trianglesOf(const Mesh& mesh) {
  std::vector<Tree::Triangle> triangles;
  for (std::size_t i = 0; i + 2 < mesh.opaque.size(); i += 3) {
    triangles.push_back({mesh.corners[mesh.opaque[i]].at,
                         mesh.corners[mesh.opaque[i + 1]].at,
                         mesh.corners[mesh.opaque[i + 2]].at});
  }
  return triangles;
}

std::vector<float> occlusionOf(const Mesh& mesh, const Tree& tree, int side,
                               float reach) {
  constexpr float kNone = -1;
  constexpr int kRays = 96;
  const auto count =
      static_cast<std::size_t>(side) * static_cast<std::size_t>(side);

  // Where on the mesh each texel is.
  struct Spot {
    std::size_t texel;
    QVector3D at;
    QVector3D out; /**< The triangle's own, to leave it by. */
    QVector3D normal;
  };
  std::vector<Spot> spots;
  std::vector<bool> taken(count);
  const auto texels = static_cast<float>(side);
  for (std::size_t i = 0; i + 2 < mesh.opaque.size(); i += 3) {
    const std::array corners{&mesh.corners[mesh.opaque[i]],
                             &mesh.corners[mesh.opaque[i + 1]],
                             &mesh.corners[mesh.opaque[i + 2]]};
    const QVector2D a = corners[0]->uv * texels;
    const QVector2D ab = (corners[1]->uv * texels) - a;
    const QVector2D ac = (corners[2]->uv * texels) - a;
    const float area = (ab.x() * ac.y()) - (ab.y() * ac.x());
    if (std::abs(area) < 1e-9F) continue;
    const QVector3D out =
        QVector3D::normal(corners[0]->at, corners[1]->at, corners[2]->at);
    const auto from = [&](float p, float q, float r) {
      return std::max(0, static_cast<int>(std::floor(std::min({p, q, r}))));
    };
    const auto to = [&](float p, float q, float r) {
      return std::min(side - 1,
                      static_cast<int>(std::ceil(std::max({p, q, r}))));
    };
    const int x0 = from(a.x(), a.x() + ab.x(), a.x() + ac.x());
    const int x1 = to(a.x(), a.x() + ab.x(), a.x() + ac.x());
    const int y0 = from(a.y(), a.y() + ab.y(), a.y() + ac.y());
    const int y1 = to(a.y(), a.y() + ab.y(), a.y() + ac.y());
    for (int y = y0; y <= y1; ++y) {
      for (int x = x0; x <= x1; ++x) {
        const QVector2D past = QVector2D(static_cast<float>(x) + 0.5F,
                                         static_cast<float>(y) + 0.5F) -
                               a;
        const float v = ((past.x() * ac.y()) - (past.y() * ac.x())) / area;
        const float w = ((ab.x() * past.y()) - (ab.y() * past.x())) / area;
        const std::size_t texel =
            (static_cast<std::size_t>(y) * static_cast<std::size_t>(side)) +
            static_cast<std::size_t>(x);
        if (v < 0 || w < 0 || v + w > 1 || taken[texel]) continue;
        taken[texel] = true;
        const auto mix = [&](QVector3D Mesh::Corner::* what) {
          return (corners[0]->*what * (1 - v - w)) + (corners[1]->*what * v) +
                 (corners[2]->*what * w);
        };
        spots.push_back({.texel = texel,
                         .at = mix(&Mesh::Corner::at),
                         .out = out,
                         .normal = mix(&Mesh::Corner::normal).normalized()});
      }
    }
  }

  // A matte wall's share of each way is its cosine: a sphere resting on it.
  const std::vector<QVector3D> sphere = waysAround(kRays);
  std::vector<float> open(count, kNone);
  onAllCores(spots.size(), [&](std::size_t i) {
    const Spot& spot = spots[i];
    // Off the skin a little, or it would be in its own way.
    const QVector3D from = spot.at + (spot.out * reach * 0.003F);
    // Turned a little more for each texel: noise, and no bands.
    const QQuaternion turn = QQuaternion::fromAxisAndAngle(
        spot.normal, static_cast<float>((spot.texel * 137) % 360));
    float light = 0;
    int rays = 0;
    for (const QVector3D& way : sphere) {
      const QVector3D to = (spot.normal + turn.rotatedVector(way)).normalized();
      if (QVector3D::dotProduct(to, spot.out) <= 0) continue;
      ++rays;
      const auto hit = tree.first(from, to, reach);
      // What is further sends more light of its own.
      light += hit ? hit->far / reach : 1;
    }
    open[spot.texel] = rays > 0 ? light / static_cast<float>(rays) : 1;
  });

  // Out over the gaps between the pieces, a texel at a time.
  for (int step = 0; step < 16; ++step) {
    const std::vector<float> before = open;
    onAllCores(static_cast<std::size_t>(side), [&](std::size_t row) {
      const int y = static_cast<int>(row);
      for (int x = 0; x < side; ++x) {
        const auto at = [&](int i, int j) {
          return (static_cast<std::size_t>(j) *
                  static_cast<std::size_t>(side)) +
                 static_cast<std::size_t>(i);
        };
        if (before[at(x, y)] != kNone) continue;
        float sum = 0;
        int found = 0;
        for (int j = std::max(y - 1, 0); j <= std::min(y + 1, side - 1); ++j) {
          for (int i = std::max(x - 1, 0); i <= std::min(x + 1, side - 1);
               ++i) {
            if (before[at(i, j)] == kNone) continue;
            sum += before[at(i, j)];
            ++found;
          }
        }
        if (found > 0) open[at(x, y)] = sum / static_cast<float>(found);
      }
    });
  }
  std::ranges::replace(open, kNone, 1.0F);
  return open;
}

std::vector<float> occlusionOf(const Relief& relief) {
  const auto side = static_cast<std::size_t>(relief.side);
  constexpr int kWays = 16;
  // As far as a sixteenth of the picture, each step half as long again.
  std::vector<int> steps;
  for (float far = 1; far < static_cast<float>(relief.side) / 16; far *= 1.5F) {
    steps.push_back(static_cast<int>(std::lround(far)));
  }
  const float tall =
      relief.deep * static_cast<float>(relief.side);  // In texels.
  std::vector<float> open(side * side);
  onAllCores(side, [&](std::size_t row) {
    for (std::size_t x = 0; x < side; ++x) {
      const float here = relief.heights[(row * side) + x];
      float light = 0;
      for (int way = 0; way < kWays; ++way) {
        const float turn = 2 * kPi * static_cast<float>(way) / kWays;
        // The horizon that way: a matte wall loses the square of its sine.
        float steepest = 0;
        for (const int step : steps) {
          const auto at = [&](std::size_t from, float by) {
            const auto moved = static_cast<std::ptrdiff_t>(from) +
                               std::lround(by * static_cast<float>(step));
            const auto whole = static_cast<std::ptrdiff_t>(side);
            return static_cast<std::size_t>(((moved % whole) + whole) % whole);
          };
          const float there = relief.heights[(at(row, std::sin(turn)) * side) +
                                             at(x, std::cos(turn))];
          steepest = std::max(steepest,
                              (there - here) * tall / static_cast<float>(step));
        }
        light += 1 / (1 + (steepest * steepest));
      }
      open[(row * side) + x] = light / kWays;
    }
  });
  return open;
}

owl3d::Solid::Grid distancesOf(const Tree& tree, QVector3D half, float cell,
                               float margin, float furthest) {
  owl3d::Solid::Grid grid{.size = {}, .first = {}, .cell = cell, .away = {}};
  for (int axis = 0; axis < 3; ++axis) {
    const float steps = std::ceil(2 * (half[axis] + margin) / cell);
    grid.size.at(static_cast<std::size_t>(axis)) =
        static_cast<std::uint32_t>(steps) + 1;
    grid.first[axis] = -steps * cell / 2;
  }
  const std::size_t row = grid.size[0];
  const std::size_t layer = row * grid.size[1];
  grid.away.resize(layer * grid.size[2]);
  // Inside, most ways out meet a triangle from its back; the odd hole in the
  // mesh changes little.
  const std::vector<QVector3D> ways = waysAround(32);
  onAllCores(grid.away.size(), [&](std::size_t i) {
    const QVector3D at =
        grid.first + (cell * QVector3D(static_cast<float>(i % row),
                                       static_cast<float>(i % layer / row),
                                       static_cast<float>(i / layer)));
    const float away = std::min(tree.distance(at), furthest);
    const auto backs = std::ranges::count_if(ways, [&](const QVector3D& way) {
      const auto hit = tree.first(at, way, kFar);
      return hit && hit->back;
    });
    const bool inside = static_cast<std::size_t>(backs) * 5 > ways.size() * 3;
    grid.away[i] = inside ? -away : away;
  });
  return grid;
}
