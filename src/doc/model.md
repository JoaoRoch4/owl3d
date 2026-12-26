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

## Functions

#### std::optional\<Model\> readModel(std::span\<const std::byte\> file)

Reads a `.mesh` file. Returns `std::nullopt` when the file is broken, cut short, has bytes left over, is of another version, or has an index to a vertex it doesn't have. Safe on any thread.

#### std::vector\<std::byte\> writeModel(const Model& model)

The same file, from a model. Places and normals come back as they were; the distances of `skin` are kept to 1/32767 of `reach`.

## The file

Numbers are little-endian. A header of 52 bytes (`OWLM`, version 1, the counts, the grid's size, origin and cell, `reach`) comes first, then the vertices, the indices and the grid's distances as 16-bit integers.

## Dependencies

- `owl/pbr/pbr.h`: `Vertex`, the format `owl::pbr::Mesh` sends to the GPU.
- `solid.h`: `Solid`.

## Usage example

```cpp
const QByteArray file = owl3d::bytesOf(":/demo/compressor.mesh");
if (const auto model = owl3d::readModel(std::as_bytes(std::span(file)))) {
  qInfo() << model->indices.size() / 3 << "triangles";
}
```
