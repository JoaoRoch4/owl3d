// SPDX-License-Identifier: BSD-3-Clause

#ifndef MODELPAINTER_H
#define MODELPAINTER_H

#include <owl/gl/gl.h>
#include <owl/pbr/gl.h>

#include <QVector3D>
#include <cstdint>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "drawparts.h"
#include "model.h"
#include "scenefile.h"

namespace owl3d {

/**
 * A model, a shape (shape.h) or a whole scene, and the confetti around it, in
 * the light of the place and with the sun's shadows: owl::pbr's Renderer, with
 * the app's confetti among what it draws. A shape may be of glass instead, by
 * the app's own shader. Unlike the cube, no order of drawing hides what is
 * behind a model: it needs a depth buffer, and Qt Quick's own is Qt's. So they
 * are drawn apart, in the Renderer's Canvas, and laid over the place. In Qt's
 * context, on the render thread; Qt's framebuffer is bound again after each
 * call.
 */
class ModelPainter {
 public:
  /** How it is drawn (Quality). */
  struct Detail {
    std::uint32_t sun_side; /**< The shadows' picture; 0: none of them. */
    std::uint32_t samples;  /**< A pixel's; no more than the GPU has. */
    std::uint32_t pieces;   /**< So much of the confetti. */
    /** Of each side of the view, so much is drawn; 0: as many as come in time
     * (owl::pbr::Pace). */
    float share;
  };

  /** The model's own pictures. */
  struct Own {};
  /** What it wears: that, a material by its name (materialOf()), or glass,
   * which is made for a shape. */
  using Skin = std::variant<Own, QString, Shape>;
  [[nodiscard]] static owl::gl::Result<ModelPainter> create(const Model& model,
                                                            const Skin& skin);
  /** All of a scene, each thing in its own materials. */
  [[nodiscard]] static owl::gl::Result<ModelPainter> create(
      const Exhibit& exhibit);

  /** Whether draw() needs the confetti behind it, for the glass to bend. */
  [[nodiscard]] bool bends() const {
    return std::holds_alternative<Glass>(body_);
  }

  /** Draws them in a picture of that size, in pixels. block: world, for the
   * app's own shaders. place: the place's light. behind: the confetti behind
   * it alone, if bends(). */
  [[nodiscard]] owl::gl::Result<void> draw(
      const World& world, const owl::gl::Buffer& block,
      const owl::gl::Texture& place, const owl::gl::Texture* behind,
      std::uint32_t width, std::uint32_t height, const Detail& detail);

  /** The picture draw() made, to lay over the place; none before it. */
  [[nodiscard]] const owl::gl::Texture* picture() const {
    return canvas_ ? &canvas_->picture() : nullptr;
  }

  /** World::sun_from_world, for a sun that way. */
  [[nodiscard]] static Mat4 sunFromWorld(QVector3D to_sun);

 private:
  using Renderer = owl::pbr::Renderer<kApi>;
  using Mesh = owl::pbr::Mesh<kApi>;
  using ShadowMap = owl::pbr::ShadowMap<kApi>;
  using Canvas = owl::pbr::Canvas<kApi>;
  using Things = std::vector<owl::pbr::Thing<kApi>>;

  /** One mesh of glass, by the app's own shader. */
  struct Glass {
    Mesh mesh;
    Pipeline pipeline;
  };
  /** One mesh of one material. */
  struct Alone {
    Mesh mesh;
    Material material;
  };
  /** A scene's. Its things point into the other two. */
  struct Crowd {
    std::vector<Mesh> meshes;
    std::vector<Material> materials;
    Things things; /**< With no place yet. */
    /** Where each of them is in the exhibit. */
    std::vector<owl::math::affine> places;

    /** They in the world, the farthest first of those one sees through. */
    [[nodiscard]] Things placed(const World& world) const;
  };
  using Drawn = std::variant<Glass, Alone, Crowd>;

  /** What the app draws itself. */
  struct Pipelines {
    Pipeline piece;
    Pipeline sun_piece;

    [[nodiscard]] static owl::gl::Result<Pipelines> make();
  };

  ModelPainter(Renderer renderer, Drawn body, Pipelines pipelines)
      : renderer_(std::move(renderer)),
        body_(std::move(body)),
        pipelines_(std::move(pipelines)) {}
  /** What draws body, whatever it is. */
  [[nodiscard]] static owl::gl::Result<ModelPainter> of(Drawn body);

  /** The canvas and the sun's picture as asked for: new ones when that
   * changes. */
  [[nodiscard]] owl::pbr::Result<void> fit(std::uint32_t width,
                                           std::uint32_t height,
                                           std::uint32_t samples);
  [[nodiscard]] owl::pbr::Result<void> fitSun(std::uint32_t side);

  Renderer renderer_;
  Drawn body_;
  Pipelines pipelines_;
  std::optional<ShadowMap> sun_;
  std::uint32_t sun_side_ = 0; /**< As asked for: the GPU may have less. */
  std::optional<Canvas> canvas_;
};

}  // namespace owl3d

#endif  // MODELPAINTER_H
