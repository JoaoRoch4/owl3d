// SPDX-License-Identifier: BSD-3-Clause

#include "modelpainter.h"

#include <expected>

#include "model.h"

namespace owl3d {

namespace {

/** The sun's picture's side, and half of what it shows: a model's farthest
 * corner is some 2 from the middle. */
constexpr std::uint32_t kSunSide = 1024;
constexpr float kSunReach = 2.2F;
/** From so far, the confetti high above still casts its shadow. */
constexpr float kSunFar = 12;

owl::pbr::Scene sceneOf(const World& world, float reach) {
  return {// The canvas is the item's whole view.
          .clip_from_world = world.view_from_world,
          .world_from_model = world.world_from_cube,
          .sun_from_world = world.sun_from_world,
          .eye = world.eye,
          .to_sun = world.to_sun,
          .sunlight = world.sunlight,
          .wall = world.wall,
          .reach = reach,
          .paler = world.skin[0]};
}

}  // namespace

owl::gl::Result<ModelPainter::Pipelines> ModelPainter::Pipelines::make() {
  auto piece =
      pipelineOf("cube_piece.vert.gles", "cube_piece.frag.gles",
                 {.blend = true, .depth_test = true, .depth_write = true},
                 "model's confetti");
  if (!piece) return std::unexpected(piece.error());
  auto sun_piece = pipelineOf(
      "skins.sunPieceVertex.gles", "skins.sunPieceFragment.gles",
      {.depth_test = true, .depth_write = true}, "confetti's shadow");
  if (!sun_piece) return std::unexpected(sun_piece.error());
  auto layer = pipelineOf("cube_ground.vert.gles", "skins.layerFragment.gles",
                          {.blend = true}, "model's picture");
  if (!layer) return std::unexpected(layer.error());
  return Pipelines{.piece = std::move(*piece),
                   .sun_piece = std::move(*sun_piece),
                   .layer = std::move(*layer)};
}

owl::gl::Result<ModelPainter> ModelPainter::create(const Model& model,
                                                   const QString& pictures) {
  auto pipelines = Pipelines::make();
  if (!pipelines) return std::unexpected(pipelines.error());
  auto material = materialOf(pictures);
  if (!material) return std::unexpected(material.error());
  owl::pbr::Device<kApi> device;
  auto renderer = Renderer::create(device);
  if (!renderer) return std::unexpected(glError(renderer.error()));
  auto mesh = Mesh::create(device, {.vertices = model.vertices,
                                    .indices = model.indices,
                                    .opaque = model.opaque});
  if (!mesh) return std::unexpected(glError(mesh.error()));
  auto sun = ShadowMap::create(device, kSunSide);
  if (!sun) return std::unexpected(glError(sun.error()));
  return ModelPainter(std::move(*renderer), std::move(*mesh),
                      std::move(*material), std::move(*sun),
                      std::move(*pipelines), model.reach);
}

Mat4 ModelPainter::sunFromWorld(QVector3D to_sun) {
  return owl::pbr::sun_view({to_sun.x(), to_sun.y(), to_sun.z()}, kSunReach,
                            kSunFar);
}

owl::pbr::Result<void> ModelPainter::fit(std::uint32_t width,
                                         std::uint32_t height) {
  if (canvas_ && canvas_->width() == width && canvas_->height() == height) {
    return {};
  }
  canvas_.reset();  // Its memory first: a phone's may not hold two.
  owl::pbr::Device<kApi> device;
  return Canvas::create(device, width, height).transform([&](Canvas canvas) {
    canvas_.emplace(std::move(canvas));
  });
}

owl::gl::Result<void> ModelPainter::draw(const World& world,
                                         const owl::gl::Buffer& block,
                                         const owl::gl::Texture& place,
                                         std::uint32_t width,
                                         std::uint32_t height) {
  owl::pbr::Device<kApi> device;
  owl::pbr::Frame<kApi> frame;
  const auto sun_pieces = [&] {
    return owl::gl::use(pipelines_.sun_piece)
        .bind("world", block)
        .viewport(kSunSide, kSunSide)
        .draw(kQuadVertices, CubeWorld::kPieces)
        .transform_error(&pbrError);
  };
  const auto pieces = [&] {
    return owl::gl::use(pipelines_.piece)
        .bind("world", block)
        .viewport(width, height)
        .push(Draw{.first = 0, .alone = 1, .unused = {}})
        .draw(kQuadVertices, CubeWorld::kPieces)
        .transform_error(&pbrError);
  };
  return fit(width, height)
      .and_then([&] {
        return renderer_.light(device, frame, sceneOf(world, reach_));
      })
      .and_then([&] { return renderer_.cast(frame, mesh_, sun_, sun_pieces); })
      .and_then([&] {
        return renderer_.draw(frame, mesh_, material_, sun_, place, *canvas_,
                              pieces);
      })
      .transform_error(&glError);
}

owl::gl::Result<void> ModelPainter::lay(const owl::gl::Buffer& block,
                                        std::uint32_t width,
                                        std::uint32_t height) const {
  if (!canvas_) return {};  // Nothing was drawn yet.
  return owl::gl::use(pipelines_.layer)
      .bind("world", block)
      .bind("layer_map", canvas_->picture())
      .viewport(width, height)
      .draw(kQuadVertices);
}

}  // namespace owl3d
