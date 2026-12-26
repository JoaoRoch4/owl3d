# Solid

## Class overview

A model's surface as distances: a grid of points around it, each with how far it is from the skin, negative inside. `CubeWorld` asks it where a piece of confetti touches the model and which way is out, 240 times a step, without looking at a triangle.

## Project structure and dependencies

- Header `src/solid.h`, namespace `owl3d`. Needs Qt Gui (`QVector3D`) and owl-stl's `owl/attributes.h`.
- `Model` holds one; `CubeWorld::setSolid()` takes it; `tools/assets/bake.cpp` (`distancesOf()`) computes the grid.

## Public types

`Solid::Grid` is what a `Solid` is made of.

| Member | Type | Description |
|---|---|---|
| `size` | `std::array<std::uint32_t, 3>` | Points along x, y and z, at least 2 each |
| `first` | `QVector3D` | Where the first point is, in the model's space |
| `cell` | `float` | The distance from one point to the next |
| `away` | `std::vector<float>` | The distances, by z, then y, then x |

## Public methods

#### explicit Solid(Grid grid)

Takes the grid over. `grid.away` must have a distance for each point; a debug build asserts it.

#### float outside(QVector3D at) const

How far `at` is from the skin, between the eight points around it; negative inside. Past the grid, the distance at its border plus the way there, which is at least the real one.

#### QVector3D outward(QVector3D at) const

The direction out of the model from `at`, of length 1. Deep inside, or halfway between two walls, where no way is better, it is straight up.

#### const Grid& grid() const

The grid, valid as long as the `Solid`. The header marks it `OWL_LIFETIMEBOUND`, so clang warns when the reference outlives it.

## Ownership and lifecycle

A value: it owns its distances and can be copied and moved. `CubeWorld` shares it through a `std::shared_ptr<const Solid>`.

## Thread safety

Immutable after construction: any number of threads may ask it at once.
