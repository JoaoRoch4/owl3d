# shape.h

## Overview

The shapes a material or the glass can have besides the cube. Each is a function: how far a point is from the skin, and which way out is. The mesh, the place of the textures and the confetti's grid all come from it, so there is no file. Namespace `owl3d`.

## Types

`Shape` is an `enum class` of `std::uint8_t`; `kShapes` has them in the menu's order.

| Value | Integer | Size, in units |
|---|---|---|
| `kCube` | 0 | 2 wide. `CubeWorld`'s own, with its own shaders: not for the functions below. |
| `kBall` | 1 | 1.15 of radius |
| `kCylinder` | 2 | 2 high, 0.92 of radius, its edges rounded by 0.14 |
| `kCapsule` | 3 | 2.92 long, 0.74 of radius |
| `kRing` | 4 | 0.92 to the middle of a tube of 0.4 |
| `kPyramid` | 5 | A base 2.3 wide, 1.95 high |
| `kOctahedron` | 6 | 0.8 from its middle to a face |

## Functions

#### QStringList shapeNames()

The names, translated, in `kShapes`' order.

#### float outsideOf(Shape shape, QVector3D at)

How far `at` is from the skin, negative inside. Exact but for the pyramid and the octahedron, whose edges are a smooth maximum of their faces' distances: near an edge it is a little less.

#### QVector3D outwardOf(Shape shape, QVector3D at)

The way out from `at`, of length 1.

#### Model modelOf(Shape shape)

The shape as a `Model`: 11 to 36 thousand triangles, each part of the skin with one whole picture on it, 1 to 2.3 units wide, and a grid of distances every 0.05 units. It takes 3 to 30 ms on a computer: call it off the GUI thread.

## The glass

`shaders/shape_skin.glsl` has the same functions with the same sizes, for the glass to follow its rays. A change in one goes in the other.
