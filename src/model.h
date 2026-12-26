// SPDX-License-Identifier: BSD-3-Clause

#ifndef MODEL_H
#define MODEL_H

#include <owl/pbr/pbr.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "solid.h"

namespace owl3d {

/**
 * A model of the user's (2026-12-26: "Adicione esse modelo no owl3d"), ready
 * to be drawn: one mesh in the middle of the world, y up, its size already
 * the world's (the cube is 2 wide). tools/assets makes the file from a glTF;
 * its pictures are apart, as the stone's.
 */
struct Model {
  std::vector<owl::pbr::Vertex> vertices; /**< In reach's units. */
  /** Three a triangle, counterclockwise from outside; the see-through ones
   * last. */
  std::vector<std::uint32_t> indices;
  std::uint32_t opaque = 0; /**< How many of the indices aren't see-through. */
  float reach = 1;          /**< Half its longest side. */
  Solid skin;
};

/** A file of writeModel()'s; nothing if it is broken or of another version. */
[[nodiscard]] std::optional<Model> readModel(std::span<const std::byte> file);

[[nodiscard]] std::vector<std::byte> writeModel(const Model& model);

}  // namespace owl3d

#endif  // MODEL_H
