# model.h

## Overview

A model ready to be drawn: one mesh, already the world's size and in its middle, with the surface the confetti lands on. `owl3d-assets` (`tools/assets`) makes the file from a glTF; the app reads it from its resources on a pool thread. Everything is in the namespace `owl3d`.

## Types

`Model` is a plain struct, movable and copyable.

| Member | Type | Description |
|---|---|---|
| `vertices` | `std::vector<owl::pbr::Vertex>` | The corners: place, normal, tangent, UV and opacity, 20 bytes each. Places are fractions of `reach`. |
| `indices` | `std::vector<std::uint32_t>` | Three a triangle, counterclockwise from outside. The see-through triangles come last. |
| `opaque` | `std::uint32_t` | How many of `indices` come before the see-through ones. |
| `reach` | `float` | Half the model's longest side, in units. The cube is 2 units wide. |
| `skin` | `Solid` | The surface for the confetti. |
| `pictures` | `Model::Pictures` | The material: `color`, `normal` and `arm`, each the bytes of a KTX2 file. Empty for a shape. |

## Functions

#### std::optional\<Model\> readModel(std::span\<const std::byte\> file)

Reads a `.owl3` file. Returns `std::nullopt` when the file is broken, cut short, has bytes left over, is of another version, or has an index to a vertex it doesn't have. Safe on any thread.

#### std::vector\<std::byte\> writeModel(const Model& model)

The same file, from a model. Places and normals come back as they were; the distances of `skin` are kept to 1/32767 of `reach`.

## The file

One `.owl3` has all of a model. Numbers are little-endian, and the parts follow each other with nothing between them.

| Part | What it has |
|---|---|
| Header, 64 bytes | `OWL3`; version 1; how many vertices, indices and opaque indices; the grid's points along x, y and z, its first point and its cell; `reach`; the bytes of each of the three pictures |
| Vertices | 20 bytes each (`owl::pbr::Vertex`) |
| Indices | 32 bits each |
| Distances | 16 bits each, in 32767ths of `reach`, by z, then y, then x |
| Pictures | Three KTX2 files whole: color, normals, and occlusion with roughness and metalness |

## Dependencies

- `owl/pbr/pbr.h`: `Vertex`, the format `owl::pbr::Mesh` sends to the GPU.
- `solid.h`: `Solid`.

## Usage example

```cpp
const QByteArray file = owl3d::bytesOf(":/demo/compressor.owl3");
if (const auto model = owl3d::readModel(std::as_bytes(std::span(file)))) {
  qInfo() << model->indices.size() / 3 << "triangles";
}
```
