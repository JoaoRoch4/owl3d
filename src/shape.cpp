// SPDX-License-Identifier: BSD-3-Clause

#include "shape.h"

#include <QCoreApplication>
#include <QMatrix4x4>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iterator>
#include <numbers>
#include <utility>
#include <vector>

namespace owl3d {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

// Their sizes, in units: shape_skin.glsl has the same.
constexpr float kBall = 1.15F;
constexpr float kCylinderHigh = 1.0F;  // Half of it.
constexpr float kCylinderWide = 0.92F;
constexpr float kCylinderRound = 0.14F;
constexpr float kCapsuleLong = 0.72F;  // Half, without the ends.
constexpr float kCapsuleWide = 0.74F;
constexpr float kRingWide = 0.92F;  // To the middle of the tube.
constexpr float kRingThick = 0.4F;
constexpr float kPyramidWide = 1.15F;  // Half of its base.
constexpr float kPyramidLow = -0.8F;
constexpr float kPyramidHigh = 1.15F;
constexpr float kOctahedron = 0.8F;  // From the middle to a face.
/** The flat ones' edges: a smooth largest of the faces' distances. */
constexpr float kSoft = 0.045F;

/** A skin: how far a point is from it, and that distance's slope there. */
struct Reading {
  float away;
  QVector3D slope;
};

Reading ballAt(QVector3D at) {
  const float far = at.length();
  return {.away = far - kBall,
          .slope = far > 1e-6F ? at / far : QVector3D(0, 1, 0)};
}

Reading cylinderAt(QVector3D at) {
  const float wide = std::hypot(at.x(), at.z());
  const QVector3D across =
      wide > 1e-6F ? QVector3D(at.x(), 0, at.z()) / wide : QVector3D(1, 0, 0);
  const QVector3D up(0, at.y() < 0 ? -1.0F : 1.0F, 0);
  const float x = wide - (kCylinderWide - kCylinderRound);
  const float y = std::abs(at.y()) - (kCylinderHigh - kCylinderRound);
  if (x > 0 && y > 0) {
    const float far = std::hypot(x, y);
    return {.away = far - kCylinderRound,
            .slope = (across * x + up * y) / std::max(far, 1e-6F)};
  }
  return {.away = std::max(x, y) - kCylinderRound,
          .slope = x > y ? across : up};
}

Reading capsuleAt(QVector3D at) {
  const QVector3D from =
      at - QVector3D(std::clamp(at.x(), -kCapsuleLong, kCapsuleLong), 0, 0);
  const float far = from.length();
  return {.away = far - kCapsuleWide,
          .slope = far > 1e-6F ? from / far : QVector3D(0, 1, 0)};
}

Reading ringAt(QVector3D at) {
  const float wide = std::hypot(at.x(), at.y());
  const QVector3D middle =
      wide > 1e-6F ? QVector3D(at.x(), at.y(), 0) * (kRingWide / wide)
                   : QVector3D(kRingWide, 0, 0);
  const QVector3D from = at - middle;
  const float far = from.length();
  return {.away = far - kRingThick,
          .slope = far > 1e-6F ? from / far : QVector3D(0, 0, 1)};
}

/** A side of the pyramid: it leans in by as much as it rises. */
QVector3D pyramidSide(QVector3D across) {
  return ((across * (kPyramidHigh - kPyramidLow)) +
          QVector3D(0, kPyramidWide, 0))
      .normalized();
}

Reading pyramidAt(QVector3D at) {
  const QVector3D top(0, kPyramidHigh, 0);
  const std::array<QVector3D, 5> ways{
      pyramidSide({1, 0, 0}), pyramidSide({-1, 0, 0}), pyramidSide({0, 0, 1}),
      pyramidSide({0, 0, -1}), QVector3D(0, -1, 0)};
  std::array<float, 5> far{};
  std::ranges::transform(ways, far.begin(), [&](QVector3D way) {
    return QVector3D::dotProduct(way, at - top);
  });
  far.back() = kPyramidLow - at.y();
  const float most = std::ranges::max(far);
  float sum = 0;
  QVector3D slope;
  for (std::size_t i = 0; i < far.size(); ++i) {
    const float share = std::exp((far.at(i) - most) / kSoft);
    sum += share;
    slope += ways.at(i) * share;
  }
  return {.away = most + (kSoft * std::log(sum)), .slope = slope / sum};
}

Reading octahedronAt(QVector3D at) {
  // The largest of eight sums is three separate ones: log(2 cosh).
  constexpr float kEach = std::numbers::inv_sqrt3_v<float>;
  float away = -kOctahedron;
  QVector3D slope;
  for (int axis = 0; axis < 3; ++axis) {
    const float x = std::abs(at[axis]) * kEach / kSoft;
    away += kSoft * (x + std::log1p(std::exp(-2 * x)));
    slope[axis] = std::copysign(std::tanh(x), at[axis]) * kEach;
  }
  return {.away = away, .slope = slope};
}

/** The triangles of a skin, a grid after another. */
class Builder {
 public:
  explicit Builder(Reading (*skin)(QVector3D)) : skin_(skin) {}

  /** A point of a sharp shape, which goes to the round skin; its place on the
   * pictures, from 0 to 1 with their top at 0; and which way they go there. */
  struct Spot {
    QVector3D at;
    float u;
    float v;
    QVector3D right;
    QVector3D up;
  };

  /** across x down quads of what spot says, from 0 to 1 each way. */
  void grid(int across, int down,
            const std::function<Spot(float, float)>& spot) {
    const auto first = static_cast<std::uint32_t>(corners_.size());
    for (int j = 0; j <= down; ++j) {
      for (int i = 0; i <= across; ++i) {
        add(spot(static_cast<float>(i) / static_cast<float>(across),
                 static_cast<float>(j) / static_cast<float>(down)));
      }
    }
    const auto row = static_cast<std::uint32_t>(across) + 1;
    for (std::uint32_t j = 0; j < static_cast<std::uint32_t>(down); ++j) {
      for (std::uint32_t i = 0; i + 1 < row; ++i) {
        const std::uint32_t at = first + (j * row) + i;
        triangle(at, at + row, at + 1);
        triangle(at + 1, at + row, at + row + 1);
      }
    }
  }

  [[nodiscard]] Model finished() &&;

 private:
  struct Corner {
    QVector3D at;
    QVector3D normal;
    QVector3D tangent;
    int side;
    float u;
    float v;
  };

  void add(const Spot& spot) {
    QVector3D at = spot.at;
    for (int step = 0; step < 8; ++step) {
      const Reading here = skin_(at);
      // Newton's: on an edge the slope is less than 1.
      at -= here.slope * (here.away / here.slope.lengthSquared());
    }
    const QVector3D n = skin_(at).slope.normalized();
    const QVector3D t =
        (spot.right - n * QVector3D::dotProduct(n, spot.right)).normalized();
    const float side =
        QVector3D::dotProduct(QVector3D::crossProduct(n, t), spot.up);
    corners_.push_back({.at = at,
                        .normal = n,
                        .tangent = t,
                        .side = side < 0 ? -1 : 1,
                        .u = spot.u,
                        .v = spot.v});
  }

  /** Counterclockwise from outside; none where a grid closes in a point. */
  void triangle(std::uint32_t a, std::uint32_t b, std::uint32_t c) {
    const QVector3D& at = corners_[a].at;
    const QVector3D out =
        QVector3D::crossProduct(corners_[b].at - at, corners_[c].at - at);
    if (out.lengthSquared() < 1e-14F) return;
    if (QVector3D::dotProduct(out, corners_[a].normal) < 0) std::swap(b, c);
    indices_.insert(indices_.end(), {a, b, c});
  }

  Reading (*skin_)(QVector3D);
  std::vector<Corner> corners_;
  std::vector<std::uint32_t> indices_;
};

/** The distances around a skin: a point every kCell, up to kMargin away. */
Solid solidOf(Reading (*skin)(QVector3D), float reach) {
  constexpr float kCell = 0.05F;
  constexpr float kMargin = 0.25F;
  const auto side =
      static_cast<std::uint32_t>(std::ceil(2 * (reach + kMargin) / kCell)) + 1;
  const float first = -0.5F * kCell * static_cast<float>(side - 1);
  Solid::Grid grid{.size = {side, side, side},
                   .first = {first, first, first},
                   .cell = kCell,
                   .away = {}};
  grid.away.reserve(std::size_t{side} * side * side);
  const auto along = [&](std::uint32_t i) {
    return first + (kCell * static_cast<float>(i));
  };
  for (std::uint32_t z = 0; z < side; ++z) {
    for (std::uint32_t y = 0; y < side; ++y) {
      for (std::uint32_t x = 0; x < side; ++x) {
        grid.away.push_back(skin({along(x), along(y), along(z)}).away);
      }
    }
  }
  return Solid(std::move(grid));
}

Model Builder::finished() && {
  float reach = 0;
  for (const Corner& corner : corners_) {
    reach = std::max({reach, std::abs(corner.at.x()), std::abs(corner.at.y()),
                      std::abs(corner.at.z())});
  }
  std::vector<owl::pbr::Vertex> vertices;
  vertices.reserve(corners_.size());
  const auto place = [&](float x) {
    return static_cast<std::int16_t>(std::lround(x / reach * 32767));
  };
  const auto spot = [](float x) {
    return static_cast<std::uint16_t>(
        std::lround(std::clamp(x, 0.0F, 1.0F) * 65535));
  };
  const auto packed = [](QVector3D way, int side) {
    return owl::pbr::packed({way.x(), way.y(), way.z()}, side);
  };
  std::ranges::transform(
      corners_, std::back_inserter(vertices), [&](const Corner& corner) {
        return owl::pbr::Vertex{
            .at = {place(corner.at.x()), place(corner.at.y()),
                   place(corner.at.z()), 32767},
            .normal = packed(corner.normal, 0),
            .tangent = packed(corner.tangent, corner.side),
            .uv = {spot(corner.u), spot(corner.v)}};
      });
  const auto opaque = static_cast<std::uint32_t>(indices_.size());
  return Model{.vertices = std::move(vertices),
               .indices = std::move(indices_),
               .opaque = opaque,
               .reach = reach,
               .skin = solidOf(skin_, reach),
               .pictures = {}};
}

/** One of a box's six faces: out of it, and right and up on it. */
struct Face {
  QVector3D out;
  QVector3D right;
  QVector3D up;
};
const std::array<Face, 6>& faces() {
  static const std::array<Face, 6> all{
      Face{.out = {1, 0, 0}, .right = {0, 0, -1}, .up = {0, 1, 0}},
      Face{.out = {-1, 0, 0}, .right = {0, 0, 1}, .up = {0, 1, 0}},
      Face{.out = {0, 1, 0}, .right = {1, 0, 0}, .up = {0, 0, -1}},
      Face{.out = {0, -1, 0}, .right = {1, 0, 0}, .up = {0, 0, 1}},
      Face{.out = {0, 0, 1}, .right = {1, 0, 0}, .up = {0, 1, 0}},
      Face{.out = {0, 0, -1}, .right = {-1, 0, 0}, .up = {0, 1, 0}}};
  return all;
}

/** An eighth of a turn each way of the middle, for x from 0 to 1. */
float slant(float x) { return std::tan((x - 0.5F) * kPi / 2); }

// A box's faces blown up: one picture on each, with no pole to gather in.
void ball(Builder& to) {
  for (const Face& face : faces()) {
    to.grid(32, 32, [&](float u, float v) {
      return Builder::Spot{
          .at = (face.out + face.right * slant(u) - face.up * slant(v))
                    .normalized() *
                kBall,
          .u = u,
          .v = v,
          .right = face.right,
          .up = face.up};
    });
  }
}

void cylinder(Builder& to) {
  constexpr int kAround = 3;  // Pictures.
  for (int part = 0; part < kAround; ++part) {
    to.grid(32, 40, [&](float u, float v) {
      const float turn = 2 * kPi * (static_cast<float>(part) + u) / kAround;
      const QVector3D out(std::sin(turn), 0, std::cos(turn));
      return Builder::Spot{.at = out * kCylinderWide +
                                 QVector3D(0, kCylinderHigh * (1 - (2 * v)), 0),
                           .u = u,
                           .v = v,
                           .right = {std::cos(turn), 0, -std::sin(turn)},
                           .up = {0, 1, 0}};
    });
  }
  // Its ends, by rings around their middle; the pictures lie flat on them.
  for (const float end : {1.0F, -1.0F}) {
    to.grid(96, 24, [&](float u, float v) {
      const float turn = 2 * kPi * u;
      const float x = std::sin(turn) * v;
      const float z = std::cos(turn) * v;
      return Builder::Spot{
          .at = {x * kCylinderWide, end * kCylinderHigh, z * kCylinderWide},
          .u = 0.5F + (0.5F * x),
          .v = 0.5F + (0.5F * end * z),
          .right = {1, 0, 0},
          .up = {0, 0, -end}};
    });
  }
}

// The ball's faces, the four around it drawn apart and a tube between them.
void capsule(Builder& to) {
  constexpr float kEnd = kPi / 4 * kCapsuleWide;  // Of a face's half.
  constexpr float kPart = kCapsuleLong + kEnd;
  for (const Face& face : faces()) {
    if (face.out.x() != 0) {
      to.grid(32, 32, [&](float u, float v) {
        return Builder::Spot{
            .at = ((face.out + face.right * slant(u) - face.up * slant(v))
                       .normalized() *
                   kCapsuleWide) +
                  (face.out * kCapsuleLong),
            .u = u,
            .v = v,
            .right = face.right,
            .up = face.up};
      });
      continue;
    }
    // Along x whichever way the face goes, half of it for each picture.
    const float way = face.right.x();
    for (const float half : {-1.0F, 1.0F}) {
      to.grid(40, 32, [&](float u, float v) {
        const float along = (half < 0 ? u - 1 : u) * kPart * way;
        const float past = std::max(std::abs(along) - kCapsuleLong, 0.0F);
        const float side = along < 0 ? -1.0F : 1.0F;
        const QVector3D lean(side * std::tan(past / kCapsuleWide), 0, 0);
        return Builder::Spot{
            .at = ((face.out + lean - face.up * slant(v)).normalized() *
                   kCapsuleWide) +
                  QVector3D(side * (std::abs(along) - past), 0, 0),
            .u = u,
            .v = v,
            .right = face.right,
            .up = face.up};
      });
    }
  }
}

void ring(Builder& to) {
  constexpr int kAround = 5;  // Pictures, and two around the tube.
  constexpr int kTube = 2;
  for (int part = 0; part < kAround; ++part) {
    for (int half = 0; half < kTube; ++half) {
      to.grid(24, 24, [&](float u, float v) {
        const float turn = 2 * kPi * (static_cast<float>(part) + u) / kAround;
        const float roll = 2 * kPi * (static_cast<float>(half) + v) / kTube;
        const QVector3D across(std::sin(turn), std::cos(turn), 0);
        const QVector3D ahead(0, 0, 1);
        return Builder::Spot{
            .at = across * (kRingWide + kRingThick * std::cos(roll)) +
                  ahead * (kRingThick * std::sin(roll)),
            .u = u,
            .v = v,
            .right = {std::cos(turn), -std::sin(turn), 0},
            .up = across * std::sin(roll) - ahead * std::cos(roll)};
      });
    }
  }
}

/** A triangle with its base on left and right, one picture as wide. */
void slope(Builder& to, QVector3D left, QVector3D right, QVector3D tip,
           int fine) {
  const float wide = (right - left).length();
  const QVector3D across = (right - left) / wide;
  const QVector3D middle = (left + right) / 2;
  const float high = (tip - middle).length();
  const QVector3D up = (tip - middle) / high;
  to.grid(fine, fine, [&](float u, float v) {
    const float x = (u - 0.5F) * wide * v;
    const float y = high * (1 - v);
    return Builder::Spot{.at = middle + across * x + up * y,
                         .u = 0.5F + (x / wide),
                         .v = 1 - (y / wide),
                         .right = across,
                         .up = up};
  });
}

void pyramid(Builder& to) {
  const QVector3D tip(0, kPyramidHigh, 0);
  constexpr float kWide = kPyramidWide;
  for (const Face& face : faces()) {
    if (face.out.y() != 0) continue;
    const QVector3D middle = face.out * kWide + QVector3D(0, kPyramidLow, 0);
    slope(to, middle - face.right * kWide, middle + face.right * kWide, tip,
          56);
  }
  to.grid(48, 48, [&](float u, float v) {
    return Builder::Spot{
        .at = {((2 * u) - 1) * kWide, kPyramidLow, (1 - (2 * v)) * kWide},
        .u = u,
        .v = v,
        .right = {1, 0, 0},
        .up = {0, 0, 1}};
  });
}

void octahedron(Builder& to) {
  constexpr float kTip = kOctahedron * std::numbers::sqrt3_v<float>;
  for (const float end : {1.0F, -1.0F}) {
    for (int part = 0; part < 4; ++part) {
      const auto corner = [&](int which) {
        const float turn = kPi / 2 * static_cast<float>(which);
        return QVector3D(std::sin(turn), 0, std::cos(turn)) * kTip;
      };
      slope(to, corner(part), corner(part + 1), {0, end * kTip, 0}, 48);
    }
  }
}

/** One of kShapes: its name, its skin, and what makes its triangles. */
struct Kind {
  const char* name;
  Reading (*skin)(QVector3D) = nullptr;
  void (*build)(Builder&) = nullptr;
};
constexpr std::array<Kind, kShapes.size()> kKinds{
    Kind{.name = QT_TRANSLATE_NOOP("owl3d::Shape", "Cube")},
    Kind{.name = QT_TRANSLATE_NOOP("owl3d::Shape", "Ball"),
         .skin = &ballAt,
         .build = &ball},
    Kind{.name = QT_TRANSLATE_NOOP("owl3d::Shape", "Cylinder"),
         .skin = &cylinderAt,
         .build = &cylinder},
    Kind{.name = QT_TRANSLATE_NOOP("owl3d::Shape", "Capsule"),
         .skin = &capsuleAt,
         .build = &capsule},
    Kind{.name = QT_TRANSLATE_NOOP("owl3d::Shape", "Ring"),
         .skin = &ringAt,
         .build = &ring},
    Kind{.name = QT_TRANSLATE_NOOP("owl3d::Shape", "Pyramid"),
         .skin = &pyramidAt,
         .build = &pyramid},
    Kind{.name = QT_TRANSLATE_NOOP("owl3d::Shape", "Octahedron"),
         .skin = &octahedronAt,
         .build = &octahedron}};

const Kind& kindOf(Shape shape) {
  return kKinds.at(static_cast<std::size_t>(shape));
}

}  // namespace

QStringList shapeNames() {
  QStringList names;
  std::ranges::transform(
      kKinds, std::back_inserter(names), [](const Kind& kind) {
        return QCoreApplication::translate("owl3d::Shape", kind.name);
      });
  return names;
}

float outsideOf(Shape shape, QVector3D at) {
  return kindOf(shape).skin(at).away;
}

QVector3D outwardOf(Shape shape, QVector3D at) {
  return kindOf(shape).skin(at).slope.normalized();
}

Model modelOf(Shape shape) {
  const Kind& kind = kindOf(shape);
  Builder builder(kind.skin);
  kind.build(builder);
  return std::move(builder).finished();
}

}  // namespace owl3d
