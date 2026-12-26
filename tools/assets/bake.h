// SPDX-License-Identifier: BSD-3-Clause

#ifndef BAKE_H
#define BAKE_H

#include <QVector3D>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "gltf.h"
#include "solid.h"

/**
 * Triangles in a tree of boxes: the nearest one to a point, and the first one
 * a ray meets, without a look at all of them. Any number of threads may ask.
 */
class Tree {
 public:
  using Triangle = std::array<QVector3D, 3>;

  explicit Tree(std::vector<Triangle> triangles);

  /** How far at is from the nearest triangle. */
  float distance(QVector3D at) const;

  struct Hit {
    float far;
    bool back; /**< It meets the triangle's back: the ray was inside. */
  };
  /** The first triangle on the way from there, no further than most. */
  std::optional<Hit> first(QVector3D from, QVector3D way, float most) const;

 private:
  struct Node {
    QVector3D low;
    QVector3D high;
    /** A leaf's first triangle, or a branch's second child: the first one is
     * the next node. */
    std::uint32_t start = 0;
    std::uint32_t count = 0; /**< A leaf's triangles; 0 for a branch. */
  };
  void split(std::uint32_t start, std::uint32_t count);

  std::vector<Triangle> triangles_;
  std::vector<Node> nodes_;
};

/** mesh's solid triangles. */
std::vector<Tree::Triangle> trianglesOf(const Mesh& mesh);

/**
 * How much of the place around it each texel of a side x side picture sees,
 * 0 to 1, rows from the top: 1 where nothing within reach is in the way. The
 * texels no triangle covers take their neighbors', for the smaller levels.
 */
std::vector<float> occlusionOf(const Mesh& mesh, const Tree& tree, int side,
                               float reach);

/** A material's heights: a square picture of them, 0 to 1, that repeats. */
struct Relief {
  std::vector<float> heights;
  int side = 0;
  float deep = 0; /**< From 0 to 1, of the picture's side. */
};

/** How much of the place each of its texels sees: the cracks are darker. */
std::vector<float> occlusionOf(const Relief& relief);

/** The distances around a mesh that goes to half on each side of the middle:
 * a point every cell, up to margin away; none is over furthest. */
owl3d::Solid::Grid distancesOf(const Tree& tree, QVector3D half, float cell,
                               float margin, float furthest);

#endif  // BAKE_H
