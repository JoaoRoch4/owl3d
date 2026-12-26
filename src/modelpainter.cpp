// SPDX-License-Identifier: BSD-3-Clause

#include "modelpainter.h"

#include <algorithm>
#include <expected>

#include "model.h"

namespace owl3d {

namespace {

/** Half of what the sun's picture shows: a model's farthest corner is some 2
 * from the middle. */
constexpr float kSunReach = 2.2F;
/** The picture's side when there are no shadows: it is still there, empty. */
constexpr std::uint32_t kNoSunSide = 16;
/** Under it, a picture the GPU has no room for is an error. */
constexpr std::uint32_t kLeastSunSide = 512;
/** From so far, the confetti high above still casts its shadow. */
constexpr float kSunFar = 12;

owl::pbr::Scene sceneOf(const World& world) {
  return {// The canvas is the item's whole view.
          .clip_from_world = world.view_from_world,
          .world_from_model = world.world_from_cube,
          .sun_from_world = world.sun_from_world,
          .eye = world.eye,
          .to_sun = world.to_sun,
          .sunlight = world.sunlight,
          .wall = world.wall,
          .reach = world.shape[0],
          .paler = world.skin[0],
          // Of a picture's width, which is a cube's face: 2 units.
          .relief = world.skin[1] / 2,
          .shadows = world.skin[2],
          .occlusion = world.skin[3],
          // As steep as skins.slang's: the relief is deeper than the pictures'.
          .bumps = world.skin[1] > 0 ? 1.6F : 1.0F};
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
                                                   const Skin& skin) {
  auto pipelines = Pipelines::make();
  if (!pipelines) return std::unexpected(pipelines.error());
  owl::pbr::Device<kApi> device;
  auto renderer = Renderer::create(device);
  if (!renderer) return std::unexpected(glError(renderer.error()));
  auto mesh = Mesh::create(device, {.vertices = model.vertices,
                                    .indices = model.indices,
                                    .opaque = model.opaque});
  if (!mesh) return std::unexpected(glError(mesh.error()));
  std::optional<Material> material;
  std::optional<Pipeline> glass;
  if (const auto* shape = std::get_if<Shape>(&skin)) {
    auto made = pipelineOf(
        "shape_glass.vert.gles", "cube_glass.frag.gles",
        {.cull = owl::gl::Cull::back, .depth_test = true, .depth_write = true},
        "glass shape", *shape);
    if (!made) return std::unexpected(made.error());
    glass.emplace(std::move(*made));
  } else {
    const auto* name = std::get_if<QString>(&skin);
    auto made =
        name != nullptr ? materialOf(*name) : materialOf(model.pictures);
    if (!made) return std::unexpected(made.error());
    material.emplace(std::move(*made));
  }
  return ModelPainter(std::move(*renderer), std::move(*mesh),
                      std::move(material), std::move(glass),
                      std::move(*pipelines));
}

Mat4 ModelPainter::sunFromWorld(QVector3D to_sun) {
  return owl::pbr::sun_view({to_sun.x(), to_sun.y(), to_sun.z()}, kSunReach,
                            kSunFar);
}

owl::pbr::Result<void> ModelPainter::fit(std::uint32_t width,
                                         std::uint32_t height,
                                         std::uint32_t samples) {
  owl::pbr::Device<kApi> device;
  samples = std::min(samples, owl::pbr::most_samples<kApi>(device));
  if (canvas_ && canvas_->width() == width && canvas_->height() == height &&
      canvas_->samples() == samples) {
    return {};
  }
  canvas_.reset();  // Its memory first: a phone's may not hold two.
  return Canvas::create(device, width, height, samples)
      .transform([&](Canvas canvas) { canvas_.emplace(std::move(canvas)); });
}

owl::pbr::Result<void> ModelPainter::fitSun(std::uint32_t side) {
  if (sun_ && sun_side_ == side) return {};
  sun_.reset();
  owl::pbr::Device<kApi> device;
  auto sun = ShadowMap::create(device, side == 0 ? kNoSunSide : side);
  // Too large for this GPU: half of it, and half again.
  for (std::uint32_t less = side / 2; !sun && less >= kLeastSunSide;
       less /= 2) {
    sun = ShadowMap::create(device, less);
  }
  return std::move(sun).transform([&](ShadowMap made) {
    sun_.emplace(std::move(made));
    sun_side_ = side;
  });
}

owl::gl::Result<void> ModelPainter::draw(
    const World& world, const owl::gl::Buffer& block,
    const owl::gl::Texture& place, const owl::gl::Texture* behind,
    std::uint32_t width, std::uint32_t height, const Detail& detail) {
  owl::pbr::Device<kApi> device;
  owl::pbr::Frame<kApi> frame;
  const auto sun_pieces = [&]() -> owl::pbr::Result<void> {
    if (detail.pieces == 0) return {};
    return owl::gl::use(pipelines_.sun_piece)
        .bind("world", block)
        .viewport(sun_->picture().width(), sun_->picture().height())
        .draw(kQuadVertices, detail.pieces)
        .transform_error(&pbrError);
  };
  const auto pieces = [&]() -> owl::pbr::Result<void> {
    if (detail.pieces == 0) return {};
    return owl::gl::use(pipelines_.piece)
        .bind("world", block)
        .viewport(width, height)
        .push(Draw{.first = 0, .alone = 1, .unused = {}})
        .draw(kQuadVertices, detail.pieces)
        .transform_error(&pbrError);
  };
  if (glass_) {
    using Gl = owl::pbr::Backend<kApi>;
    return fit(width, height, detail.samples)
        .and_then([&]() -> owl::pbr::Result<void> {
          Gl::begin(frame, canvas_->target(), {});
          auto drawn =
              owl::gl::use(*glass_)
                  .bind("world", block)
                  .bind("place_map", place)
                  .bind("behind_map", *behind)
                  .viewport(width, height)
                  .draw_indexed(mesh_.buffers().array.id(), 0, mesh_.all())
                  .transform_error(&pbrError)
                  .and_then(pieces);
          Gl::end(frame, canvas_->target());
          return drawn;
        })
        .transform_error(&glError);
  }
  return fit(width, height, detail.samples)
      .and_then([&] { return fitSun(detail.sun_side); })
      .and_then([&] { return renderer_.light(device, frame, sceneOf(world)); })
      .and_then([&] { return renderer_.cast(frame, mesh_, *sun_, sun_pieces); })
      .and_then([&] {
        return renderer_.draw(frame, mesh_, *material_, *sun_, place, *canvas_,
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
