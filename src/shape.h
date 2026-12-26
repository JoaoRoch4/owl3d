// SPDX-License-Identifier: BSD-3-Clause

#ifndef SHAPE_H
#define SHAPE_H

#include <QStringList>
#include <QVector3D>
#include <array>
#include <cstdint>

#include "model.h"

namespace owl3d {

/**
 * What a material or the glass can be the skin of (the user, 2026-12-26:
 * "adiciona mais formas"). The cube is CubeWorld's own and has its shaders;
 * the others are made here, of no file: a surface known by a function, and a
 * Model out of it. The numbers are shape_skin.glsl's.
 */
enum class Shape : std::uint8_t {
  kCube,
  kBall,
  kCylinder,
  kCapsule,
  kRing,
  kPyramid,
  kOctahedron,
};
inline constexpr std::array kShapes{
    Shape::kCube, Shape::kBall,    Shape::kCylinder,  Shape::kCapsule,
    Shape::kRing, Shape::kPyramid, Shape::kOctahedron};

/** Their names, in kShapes' order, in the app's language. */
[[nodiscard]] QStringList shapeNames();

/** How far at is from a shape's skin, near it, and negative inside: shape
 * isn't the cube. */
[[nodiscard]] float outsideOf(Shape shape, QVector3D at);
/** The way out from there, of length 1. */
[[nodiscard]] QVector3D outwardOf(Shape shape, QVector3D at);

/**
 * A shape as the models are: its triangles, each piece of its skin with the
 * whole of the pictures on it, some 1 to 2 units wide; and what the confetti
 * lands on. shape isn't the cube. It takes some hundredths of a second: not
 * on the GUI thread.
 */
[[nodiscard]] Model modelOf(Shape shape);

}  // namespace owl3d

#endif  // SHAPE_H
