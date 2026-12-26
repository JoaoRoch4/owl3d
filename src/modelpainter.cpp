// SPDX-License-Identifier: BSD-3-Clause

#include "modelpainter.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <span>
#include <utility>
#include <vector>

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
  return Pipelines{.piece = std::move(*piece),
                   .sun_piece = std::move(*sun_piece)};
}

owl::gl::Result<ModelPainter> ModelPainter::of(Drawn body) {
  auto pipelines = Pipelines::make();
  if (!pipelines) return std::unexpected(pipelines.error());
  owl::pbr::Device<kApi> device;
  auto renderer = Renderer::create(device);
  if (!renderer) return std::unexpected(glError(renderer.error()));
  return ModelPainter(std::move(*renderer), std::move(body),
                      std::move(*pipelines));
}

owl::gl::Result<ModelPainter> ModelPainter::create(const Model& model,
                                                   const Skin& skin) {
  owl::pbr::Device<kApi> device;
  auto mesh = Mesh::create(device, {.vertices = model.vertices,
                                    .indices = model.indices,
                                    .opaque = model.opaque});
  if (!mesh) return std::unexpected(glError(mesh.error()));
  if (const auto* shape = std::get_if<Shape>(&skin)) {
    auto glass = pipelineOf(
        "shape_glass.vert.gles", "cube_glass.frag.gles",
        {.cull = owl::gl::Cull::back, .depth_test = true, .depth_write = true},
        "glass shape", *shape);
    if (!glass) return std::unexpected(glass.error());
    return of(Glass{.mesh = std::move(*mesh), .pipeline = std::move(*glass)});
  }
  const auto* name = std::get_if<QString>(&skin);
  auto material =
      name != nullptr ? materialOf(*name) : materialOf(model.pictures);
  if (!material) return std::unexpected(material.error());
  return of(Alone{.mesh = std::move(*mesh), .material = std::move(*material)});
}

owl::gl::Result<ModelPainter> ModelPainter::create(const Exhibit& exhibit) {
  const owl::model::Scene& scene = exhibit.scene;
  owl::pbr::Device<kApi> device;
  Crowd made;
  for (const auto& shape : scene.shapes) {
    auto mesh = Mesh::create(
        device, {.vertices = shape.vertices,
                 .indices = shape.indices,
                 .opaque = static_cast<std::uint32_t>(shape.indices.size())});
    if (!mesh) return std::unexpected(glError(mesh.error()));
    made.meshes.push_back(std::move(*mesh));
  }
  // Each picture once, whoever wears it.
  std::vector<Material::Shared> pictures(scene.textures.size());
  const auto picture = [&](const std::optional<std::uint32_t>& which,
                           std::array<std::uint8_t, 3> plain) {
    if (which && pictures[*which]) {
      return owl::pbr::Result<Material::Shared>(pictures[*which]);
    }
    owl::pbr::Picture data;
    if (which) {
      const auto& texture = scene.textures[*which];
      data = {.bytes = texture.bytes,
              .width = texture.width,
              .height = texture.height};
    }
    auto read = Material::picture(device, data, plain);
    if (read && which) pictures[*which] = *read;
    return read;
  };
  // The last one is for what wears nothing.
  std::vector<owl::model::Skin> skins = scene.skins;
  skins.push_back({.name = {}, .tint = {0.8F, 0.8F, 0.8F}});
  for (const auto& skin : skins) {
    auto color = picture(skin.color, {255, 255, 255});
    if (!color) return std::unexpected(glError(color.error()));
    auto normal = picture(skin.normal, {128, 128, 255});
    if (!normal) return std::unexpected(glError(normal.error()));
    auto arm = picture(skin.arm, {255, 255, 255});
    if (!arm) return std::unexpected(glError(arm.error()));
    made.materials.push_back(
        Material::of(std::move(*color), std::move(*normal), std::move(*arm)));
  }
  for (const auto& thing : scene.things) {
    const auto& shape = scene.shapes[thing.shape];
    for (const auto& part : shape.parts) {
      const std::size_t worn =
          part.slot < thing.wears.size()
              ? thing.wears[part.slot].value_or(scene.skins.size())
              : scene.skins.size();
      const auto& skin = skins[worn];
      made.things.push_back({.mesh = &made.meshes[thing.shape],
                             .material = &made.materials[worn],
                             .item = {.tint = {skin.tint.x, skin.tint.y,
                                               skin.tint.z, skin.opaque},
                                      .laid = {part.scale.x, part.scale.y,
                                               part.move.x, part.move.y},
                                      .reach = shape.reach,
                                      .rough = skin.rough,
                                      .metal = skin.metal,
                                      .glow = skin.glow,
                                      .clear = skin.clear ? 1.0F : 0.0F,
                                      .bumps = skin.bumps},
                             .first = part.first,
                             .count = part.count,
                             .see_through = skin.see_through});
      made.places.push_back(exhibit.placed * thing.place);
    }
  }
  return of(std::move(made));
}

ModelPainter::Things ModelPainter::Crowd::placed(const World& world) const {
  const Mat4& turn = world.world_from_cube;
  const auto way = [&](owl::math::vec3 v, std::size_t row) {
    return (turn[row] * v.x) + (turn[row + 4] * v.y) + (turn[row + 8] * v.z);
  };
  Things made = things;
  for (std::size_t i = 0; i < made.size(); ++i) {
    const owl::math::affine& place = places[i];
    for (std::size_t row = 0; row < 3; ++row) {
      made[i].item.place.at(row) = {way(place.x, row), way(place.y, row),
                                    way(place.z, row),
                                    way(place.at, row) + turn[row + 12]};
    }
  }
  const auto away = [&](const owl::pbr::Thing<kApi>& thing) {
    float sum = 0;
    for (std::size_t row = 0; row < 3; ++row) {
      const float along = thing.item.place.at(row)[3] - world.eye[row];
      sum += along * along;
    }
    return sum;
  };
  std::ranges::stable_sort(made, std::ranges::greater{}, away);
  return made;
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
  if (const auto* glass = std::get_if<Glass>(&body_)) {
    using Gl = owl::pbr::Backend<kApi>;
    return fit(width, height, detail.samples)
        .and_then([&]() -> owl::pbr::Result<void> {
          Gl::begin(frame, canvas_->target(), {});
          auto drawn = owl::gl::use(glass->pipeline)
                           .bind("world", block)
                           .bind("place_map", place)
                           .bind("behind_map", *behind)
                           .viewport(width, height)
                           .draw_indexed(glass->mesh.buffers().array.id(), 0,
                                         glass->mesh.all())
                           .transform_error(&pbrError)
                           .and_then(pieces);
          Gl::end(frame, canvas_->target());
          return drawn;
        })
        .transform_error(&glError);
  }
  // The one or the many: what casts a shadow, and what is drawn.
  const auto* crowd = std::get_if<Crowd>(&body_);
  const auto* alone = std::get_if<Alone>(&body_);
  const Things things = crowd != nullptr ? crowd->placed(world) : Things{};
  const std::span<const owl::pbr::Thing<kApi>> all = things;
  return fit(width, height, detail.samples)
      .and_then([&] { return fitSun(detail.sun_side); })
      .and_then([&] { return renderer_.light(device, frame, sceneOf(world)); })
      .and_then([&] {
        return alone != nullptr
                   ? renderer_.cast(frame, alone->mesh, *sun_, sun_pieces)
                   : renderer_.cast(frame, all, *sun_, sun_pieces);
      })
      .and_then([&] {
        return alone != nullptr
                   ? renderer_.draw(frame, alone->mesh, alone->material, *sun_,
                                    place, *canvas_, pieces)
                   : renderer_.draw(frame, all, *sun_, place, *canvas_, pieces);
      })
      .transform_error(&glError);
}

}  // namespace owl3d
