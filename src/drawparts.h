// SPDX-License-Identifier: BSD-3-Clause

#ifndef DRAWPARTS_H
#define DRAWPARTS_H

#include <owl/gl/gl.h>
#include <owl/pbr/gl.h>

#include <QByteArray>
#include <QMatrix4x4>
#include <QString>
#include <QVector3D>
#include <array>
#include <cstdint>
#include <string>

#include "cubeworld.h"
#include "shape.h"

// What the drawings share, the cube's (cubeview.cpp) and the models'
// (modelpainter.cpp): the block every shader reads, and the shaders and the
// textures out of the app's resources.
namespace owl3d {

using Pipeline = owl::gl::pipeline<owl::gl::kind::graphics>;
using owl::pbr::Mat4;
using owl::pbr::Vec4;

/** owl::pbr's classes, on what Qt Quick draws with. */
inline constexpr owl::pbr::Api kApi = owl::pbr::Api::opengles;
using Material = owl::pbr::Material<kApi>;

/** cube_world.glsl's World and slang/skins.slang's, by std140. */
struct World {
  struct Piece {
    Vec4 at;
    Vec4 turn;
    Vec4 color;
  };
  Mat4 clip_from_world;
  Mat4 clip_from_view;
  Mat4 world_from_cube;
  Mat4 view_from_world;
  Vec4 eye;
  Vec4 to_sun;
  Vec4 sunlight;
  std::array<Vec4, 9> wall;
  std::array<Piece, CubeWorld::kPieces> pieces;
  Mat4 sun_from_world; /**< The sun's view: -1 to 1, its depth 0 to 1. */
  /** x: times its picture's color; y: a wall's relief; z: 0 for no shadows;
   * w: the ambient occlusion's side (Quality). */
  Vec4 skin;
  Vec4 shape; /**< x: Model::reach, of a model or of a shape. */
};
static_assert(sizeof(World) == 448 + (48 * CubeWorld::kPieces) + 96);
/** The least an OpenGL ES 3 driver holds in a block. */
static_assert(sizeof(World) <= 16384);

/** cube_piece.vert.gles's Draw. */
struct Draw {
  std::int32_t first;
  std::int32_t alone;
  std::array<std::int32_t, 2> unused;
};
static_assert(sizeof(Draw) == 16);

constexpr std::uint32_t kQuadVertices = 6;

[[nodiscard]] Vec4 vec4(QVector3D xyz, float w);
[[nodiscard]] Mat4 mat4(const QMatrix4x4& from);

/** A resource's bytes, not copied where the app holds them as they are (rcc
 * compresses what shrinks); empty if there is none. */
[[nodiscard]] QByteArray bytesOf(const QString& path);

/** The program of two of shaders/'s files; name is for its errors. shape: the
 * one it is for, where they include shape_skin.glsl. */
[[nodiscard]] owl::gl::Result<Pipeline> pipelineOf(
    const QString& vertex, const QString& fragment,
    const owl::gl::DrawState& state, const std::string& name,
    Shape shape = Shape::kCube);

/** name_color.ktx2, name_normal.ktx2 and name_arm.ktx2, of the demo's
 * resources, on the GPU: in ASTC if it samples it. */
[[nodiscard]] owl::gl::Result<Material> materialOf(const QString& name);
/** A model's own. */
[[nodiscard]] owl::gl::Result<Material> materialOf(
    const owl::model::Pictures& pictures);

/** The one library's error as the other's: owl::pbr draws with owl::gl. */
[[nodiscard]] owl::gl::Error glError(owl::pbr::Error error);
[[nodiscard]] owl::pbr::Error pbrError(const owl::gl::Error& error);

}  // namespace owl3d

#endif  // DRAWPARTS_H
