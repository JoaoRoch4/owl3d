// SPDX-License-Identifier: BSD-3-Clause

#include "cubeview.h"

#include <GLES3/gl32.h>
#include <owl/gl/gl.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QDebug>
#include <QMatrix4x4>
#include <QMetaObject>
#include <QOpenGLContext>
#include <QPointer>
#include <QQuickWindow>
#include <QRandomGenerator>
#include <QRect>
#include <QSGRenderNode>
#include <QSGRendererInterface>
#include <QString>
#include <QTime>
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "drawparts.h"
#include "environment.h"
#include "model.h"
#include "modelpainter.h"
#include "quality.h"

namespace owl3d {

namespace {

/** cube_cube.vert.gles's six faces of 11 by 11 quads. */
constexpr std::uint32_t kCubeVertices = 6 * 11 * 11 * 6;

/** One of CubeView::looks. */
struct Look {
  enum class Kind : std::uint8_t {
    kGlass, /**< A shape of glass. */
    kSkin,  /**< A shape in a material's pictures. */
    kModel, /**< The model, which has its own shape. */
  };
  const char* name;
  Kind kind = Kind::kSkin;
  /** Its pictures, among the demo's: materialOf(). A model's one file. */
  const char* pictures = "";
  /** Times their color: the stone's are of a very dark one. */
  float paler = 1;
  /** How deep a skin's lowest crack is, in units, the face being 2 wide:
   * deeper than theirs, as a small cube needs (the user, 2026-12-26: "O pbr
   * ainta meio plano", "Principalmente nos tijolos"). The one their pictures
   * were made for (owl-stl, tools/assets/README.md). */
  float relief = 0;
};
/** The user's: the glass, the stone, and on 2026-12-26 seven materials more,
 * the compressor ("Adicione esse modelo no owl3d") and five models ("Baixa
 * alguns modelos 3d"), all of Poly Haven's. */
constexpr std::array kLooks{
    Look{.name = QT_TRANSLATE_NOOP("owl3d::CubeView", "Glass"),
         .kind = Look::Kind::kGlass},
    Look{.name = QT_TRANSLATE_NOOP("owl3d::CubeView", "Stone"),
         .pictures = "rock",
         .paler = 2.2F,
         .relief = 0.06F},
    Look{.name = QT_TRANSLATE_NOOP("owl3d::CubeView", "Terracotta"),
         .pictures = "terracotta",
         .relief = 0.02F},
    Look{.name = QT_TRANSLATE_NOOP("owl3d::CubeView", "Floor tiles"),
         .pictures = "tiles",
         .relief = 0.03F},
    Look{.name = QT_TRANSLATE_NOOP("owl3d::CubeView", "Checkered tiles"),
         .pictures = "checkered",
         .relief = 0.025F},
    Look{.name = QT_TRANSLATE_NOOP("owl3d::CubeView", "Herringbone"),
         .pictures = "herringbone",
         .relief = 0.045F},
    Look{.name = QT_TRANSLATE_NOOP("owl3d::CubeView", "Pavement"),
         .pictures = "pavement",
         .relief = 0.04F},
    Look{.name = QT_TRANSLATE_NOOP("owl3d::CubeView", "Old brick"),
         .pictures = "brick",
         .relief = 0.1F},
    Look{.name = QT_TRANSLATE_NOOP("owl3d::CubeView", "Whitewashed brick"),
         .pictures = "whitewashed",
         .relief = 0.055F},
    Look{.name = QT_TRANSLATE_NOOP("owl3d::CubeView", "Air compressor"),
         .kind = Look::Kind::kModel,
         .pictures = "compressor"},
    Look{.name = QT_TRANSLATE_NOOP("owl3d::CubeView", "Treasure chest"),
         .kind = Look::Kind::kModel,
         .pictures = "chest"},
    Look{.name = QT_TRANSLATE_NOOP("owl3d::CubeView", "Lantern"),
         .kind = Look::Kind::kModel,
         .pictures = "lantern"},
    Look{.name = QT_TRANSLATE_NOOP("owl3d::CubeView", "Ukulele"),
         .kind = Look::Kind::kModel,
         .pictures = "ukulele"},
    Look{.name = QT_TRANSLATE_NOOP("owl3d::CubeView", "Movie camera"),
         .kind = Look::Kind::kModel,
         .pictures = "moviecamera"},
    Look{.name = QT_TRANSLATE_NOOP("owl3d::CubeView", "Fuel barrel"),
         .kind = Look::Kind::kModel,
         .pictures = "barrel"}};

[[nodiscard]] const Look& lookAt(int which) {
  return kLooks.at(static_cast<std::size_t>(which));
}

/** On a thread of the pool; nullptr if it can't be read. */
[[nodiscard]] std::shared_ptr<const Model> readModelOf(const QString& path) {
  const QByteArray file = bytesOf(path);
  auto model = Model::read(std::as_bytes(std::span(file)));
  return model ? std::make_shared<const Model>(std::move(*model)) : nullptr;
}

/** A place by day and one by night (the user's HDRIs, 2026-12-25). */
struct Place {
  const char* file;
  float exposed; /**< How bright a white wall in its sun is. */
};
constexpr Place kDay{.file = "simons_town_rocks.hdr", .exposed = 4.4F};
constexpr Place kNight{.file = "golden_bay.hdr", .exposed = 1.6F};

/** On a thread of the pool; nullptr if it can't be read. */
std::shared_ptr<const Environment> readPlace(const Place& place) {
  const QByteArray file =
      bytesOf(QStringLiteral(":/demo/") + QString::fromLatin1(place.file));
  const auto picture = readHdr(std::as_bytes(
      std::span(file.constData(), static_cast<std::size_t>(file.size()))));
  if (!picture) return nullptr;
  auto environment = Environment::of(*picture, place.exposed);
  if (!environment) return nullptr;
  return std::make_shared<const Environment>(std::move(*environment));
}

/** The demo's shaders of name, or of vertex and fragment where they aren't
 * both its own. */
[[nodiscard]] owl::gl::Result<Pipeline> cubePipeline(
    const QString& name, owl::gl::Cull cull, const QString& vertex = {},
    const QString& fragment = {}) {
  const auto file = [&](const QString& given, const char* stage) {
    return given.isEmpty()
               ? QStringLiteral("cube_") + name + QString::fromLatin1(stage) +
                     QStringLiteral(".gles")
               : given;
  };
  return pipelineOf(file(vertex, ".vert"), file(fragment, ".frag"),
                    {.cull = cull, .blend = true},
                    "cube " + name.toStdString());
}

owl::gl::Result<owl::gl::Texture> textureOf(const Environment& place) {
  std::vector<owl::gl::Level> levels;
  levels.reserve(place.levels.size());
  for (const Environment::Level& level : place.levels) {
    levels.push_back({.width = static_cast<std::uint32_t>(level.width),
                      .height = static_cast<std::uint32_t>(level.height),
                      .bytes = level.bytes});
  }
  return owl::gl::Texture::create({.width = levels.front().width,
                                   .height = levels.front().height,
                                   .levels = levels});
}

/** Qt's context names GLES's functions: the vkg's loader. */
owl::gl::Proc proc(const char* name) {
  QOpenGLContext* context = QOpenGLContext::currentContext();
  return context != nullptr ? context->getProcAddress(name) : nullptr;
}

/** glGetString's bytes, which are chars. */
QString words(GLenum of) {
  const GLubyte* value = glGetString(of);
  return value != nullptr
             ? QString::fromLatin1(std::bit_cast<const char*>(value))
             : QStringLiteral("?");
}

/** What the item hands over, with the GUI thread waiting. */
struct Frame {
  QSizeF size;
  World world{}; /**< Without what only the render thread knows. */
  QMatrix4x4 view_from_world;
  std::uint32_t behind = 0;
  int look = 0;
  Shape shape = Shape::kCube; /**< With no model, it is the cube. */
  qreal pixels = 1;           /**< Of the screen, a dp. */
  ModelPainter::Detail detail{};
};

[[nodiscard]] Frame frameOf(const CubeWorld& world, const Environment& place,
                            QSizeF size, int which, const Model* model,
                            const Quality& quality) {
  const Look& look = lookAt(which);
  const bool glass = look.kind == Look::Kind::kGlass;
  QMatrix4x4 world_from_cube;
  world_from_cube.rotate(world.turned());
  Frame frame{
      .size = size,
      .world = {.clip_from_world = {},
                .clip_from_view = {},
                .world_from_cube = mat4(world_from_cube),
                .view_from_world = mat4(world.clipFromWorld()),
                .eye = vec4(world.eye(),
                            static_cast<float>(size.width() / size.height())),
                .to_sun = vec4(place.to_sun, 1),
                .sunlight = vec4(place.sunlight, glass ? 1.0F : 0.0F),
                .wall = {},
                .pieces = {},
                .sun_from_world = ModelPainter::sunFromWorld(place.to_sun),
                .skin = {look.paler, look.relief,
                         quality.shadowSide() > 0 ? 1.0F : 0.0F,
                         static_cast<float>(quality.occlusionSide())},
                .shape = {model != nullptr ? model->reach : 1, 0, 0, 0}},
      .view_from_world = world.clipFromWorld(),
      .look = which};
  std::ranges::transform(place.wall, frame.world.wall.begin(),
                         [](QVector3D term) { return vec4(term, 0); });
  const CubeWorld::Order order = world.order();
  const bool particles = quality.particles();
  // The glass bends the confetti behind it. Before a model there is none
  // (Order), but what is further than its middle is behind it: the first ones.
  const auto further =
      std::ranges::find_if(order.pieces, [&](std::uint16_t which) {
        const QVector3D from = world.eye() - world.pieces()[which].at;
        return from.lengthSquared() < world.eye().lengthSquared();
      });
  const auto behind =
      model != nullptr
          ? static_cast<std::uint32_t>(further - order.pieces.begin())
          : static_cast<std::uint32_t>(order.behind);
  frame.behind = particles ? behind : 0;
  frame.detail = {.sun_side = quality.shadowSide(),
                  .samples = quality.samples(),
                  .pieces = particles ? std::uint32_t{CubeWorld::kPieces} : 0U};
  std::ranges::transform(
      order.pieces, frame.world.pieces.begin(),
      [&](std::uint16_t which) -> World::Piece {
        const CubeWorld::Piece& piece = world.pieces()[which];
        return {.at = vec4(piece.at, piece.size * piece.shown()),
                .turn = {piece.turn.x(), piece.turn.y(), piece.turn.z(),
                         piece.turn.scalar()},
                .color = vec4(piece.color, piece.round ? 1.0F : 0.0F)};
      });
  return frame;
}

/**
 * The drawing, on the render thread and in Qt's own context. No depth
 * buffer: Qt Quick keeps its own there, so the order does its work
 * (CubeWorld::order). For a model, and any shape but the cube, no order would
 * do: ModelPainter.
 */
class CubeNode final : public QSGRenderNode {
 public:
  /** refused: it can't be drawn here; told: the driver's name, and the most
   * samples a pixel it has. */
  CubeNode(std::function<void()> refused,
           std::function<void(QString, std::uint32_t)> told)
      : refused_(std::move(refused)), told_(std::move(told)) {}
  ~CubeNode() override { releaseResources(); }
  CubeNode(const CubeNode&) = delete;
  CubeNode& operator=(const CubeNode&) = delete;

  void set(const Frame& frame, std::shared_ptr<const Model> model,
           std::shared_ptr<const Environment> place) {
    // The GPU holds one look's pictures, and one model, at a time.
    if (frame.look != frame_.look || model != model_) worn_out_ = true;
    frame_ = frame;
    model_ = std::move(model);
    if (place != place_) stale_ = true;
    place_ = std::move(place);
    markDirty(DirtyMaterial);
  }

  void render(const RenderState* state) override {
    if (failed_ || !place_ || frame_.size.isEmpty()) return;
    if (const auto drawn = draw(*state); !drawn) fail(drawn.error());
  }

  /** The context goes, or the node does: GL's objects with it. */
  void releaseResources() override {
    behind_.reset();
    place_map_.reset();
    material_.reset();
    painter_.reset();
    made_.reset();
  }

  StateFlags changedStates() const override {
    return DepthState | StencilState | ScissorState | ColorState | BlendState |
           CullState | ViewportState | RenderTargetState;
  }
  RenderingFlags flags() const override { return BoundedRectRendering; }
  QRectF rect() const override { return {QPointF(), frame_.size}; }

 private:
  struct Made {
    Pipeline ground;
    Pipeline piece;
    Pipeline cube;
    Pipeline glass;
    Pipeline shadow;
    owl::gl::Buffer world;
  };
  /** The confetti behind the cube, for the glass to bend. */
  struct Behind {
    owl::gl::Texture picture;
    owl::gl::Target target;
  };

  [[nodiscard]] static owl::gl::Result<Made> make() {
    if (const auto loaded = owl::gl::init(&proc); !loaded) {
      return std::unexpected(loaded.error());
    }
    auto ground = cubePipeline(QStringLiteral("ground"), owl::gl::Cull::none);
    if (!ground) return std::unexpected(ground.error());
    auto piece = cubePipeline(QStringLiteral("piece"), owl::gl::Cull::none);
    if (!piece) return std::unexpected(piece.error());
    const QString shape = QStringLiteral("cube_cube.vert.gles");
    auto cube = cubePipeline(QStringLiteral("wall"), owl::gl::Cull::back, shape,
                             QStringLiteral("skins.wallFragment.gles"));
    if (!cube) return std::unexpected(cube.error());
    auto glass =
        cubePipeline(QStringLiteral("glass"), owl::gl::Cull::back, shape);
    if (!glass) return std::unexpected(glass.error());
    auto shadow = cubePipeline(QStringLiteral("shadow"), owl::gl::Cull::none);
    if (!shadow) return std::unexpected(shadow.error());
    auto world = owl::gl::Buffer::create(
        {.size = sizeof(World), .usage = owl::gl::Usage::uniform});
    if (!world) return std::unexpected(world.error());
    return Made{.ground = std::move(*ground),
                .piece = std::move(*piece),
                .cube = std::move(*cube),
                .glass = std::move(*glass),
                .shadow = std::move(*shadow),
                .world = std::move(*world)};
  }

  /** Half the view's pixels are enough: the glass bends it anyway. */
  [[nodiscard]] static owl::gl::Result<Behind> behindOf(std::uint32_t width,
                                                        std::uint32_t height) {
    auto picture = owl::gl::Texture::create({.width = width, .height = height});
    if (!picture) return std::unexpected(picture.error());
    auto target = owl::gl::Target::create(*picture);
    if (!target) return std::unexpected(target.error());
    return Behind{.picture = std::move(*picture), .target = std::move(*target)};
  }

  /** Draws them there, and goes back to Qt's framebuffer. */
  [[nodiscard]] owl::gl::Result<void> drawBehind(std::uint32_t width,
                                                 std::uint32_t height) {
    if (!behind_ || behind_->picture.width() != width ||
        behind_->picture.height() != height) {
      auto behind = behindOf(width, height);
      if (!behind) return std::unexpected(behind.error());
      behind_.emplace(std::move(*behind));
    }
    GLint qts = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &qts);
    glBindFramebuffer(GL_FRAMEBUFFER, behind_->target.id());
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    owl::gl::Result<void> drawn;
    if (frame_.behind > 0) {
      drawn = owl::gl::use(made_->piece)
                  .bind("world", made_->world)
                  .into(behind_->target)
                  .push(Draw{.first = 0, .alone = 1, .unused = {}})
                  .draw(kQuadVertices, frame_.behind);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(qts));
    return drawn;
  }

  [[nodiscard]] owl::gl::Result<void> draw(const RenderState& state) {
    if (!made_) {
      auto made = make();
      if (!made) return std::unexpected(made.error());
      made_.emplace(std::move(*made));
      told_(words(GL_RENDERER) + QStringLiteral("\n") + words(GL_VERSION),
            owl::pbr::most_samples<kApi>({}));
    }
    if (const auto worn = wear(); !worn) return worn;
    if (!place_map_ || stale_) {
      auto map = textureOf(*place_);
      if (!map) return std::unexpected(map.error());
      place_map_.emplace(std::move(*map));
      stale_ = false;
    }
    glDisable(GL_STENCIL_TEST);
    // Qt's viewport, whatever it draws into.
    std::array<GLint, 4> viewport{};
    glGetIntegerv(GL_VIEWPORT, viewport.data());

    const QMatrix4x4 clip_from_view = clipFromView(state);
    frame_.world.clip_from_view = mat4(clip_from_view);
    frame_.world.clip_from_world =
        mat4(clip_from_view * frame_.view_from_world);
    frame_.world.to_sun[3] = static_cast<float>(inheritedOpacity());
    made_->world.update(std::as_bytes(std::span(&frame_.world, 1)));
    const bool glass = lookAt(frame_.look).kind == Look::Kind::kGlass;
    if (glass) {
      const auto half = [](qreal dp) {
        return static_cast<std::uint32_t>(std::max(1, qRound(dp)));
      };
      // Its dp: on a phone, half its pixels.
      const auto drawn =
          drawBehind(half(frame_.size.width()), half(frame_.size.height()));
      if (!drawn) return std::unexpected(drawn.error());
    }
    if (model_) {
      const auto drawn = painter_->draw(
          frame_.world, made_->world, *place_map_,
          behind_ ? &behind_->picture : nullptr, pixels(frame_.size.width()),
          pixels(frame_.size.height()), frame_.detail);
      if (!drawn) return std::unexpected(drawn.error());
    }
    // The clip of an ancestor comes as a scissor; nothing here uses the rest.
    const QRect clip = state.scissorRect();
    glScissor(clip.x(), clip.y(), clip.width(), clip.height());
    (state.scissorEnabled() ? glEnable : glDisable)(GL_SCISSOR_TEST);

    const auto with = [&](const Pipeline& pipeline) {
      auto bound = owl::gl::use(pipeline);
      bound.bind("world", made_->world)
          .viewport(static_cast<std::uint32_t>(viewport[2]),
                    static_cast<std::uint32_t>(viewport[3]));
      return bound;
    };
    const auto pieces = [&](std::uint32_t first, std::uint32_t count) {
      if (count == 0) return owl::gl::Result<void>();
      return with(made_->piece)
          .push(Draw{.first = static_cast<std::int32_t>(first),
                     .alone = 0,
                     .unused = {}})
          .draw(kQuadVertices, count);
    };
    const std::uint32_t all = frame_.detail.pieces;
    const auto shadows = [&] {
      if (all == 0 || frame_.detail.sun_side == 0) {
        return owl::gl::Result<void>();
      }
      return with(made_->shadow).draw(kQuadVertices, all);
    };
    if (model_) {
      return with(made_->ground)
          .bind("place_map", *place_map_)
          .draw(kQuadVertices)
          .and_then([&] {
            return painter_->lay(made_->world,
                                 static_cast<std::uint32_t>(viewport[2]),
                                 static_cast<std::uint32_t>(viewport[3]));
          });
    }
    return with(made_->ground)
        .bind("place_map", *place_map_)
        .draw(kQuadVertices)
        .and_then([&] { return pieces(0, frame_.behind); })
        .and_then([&] {
          if (glass) {
            return with(made_->glass)
                .bind("place_map", *place_map_)
                .bind("behind_map", behind_->picture)
                .draw(kCubeVertices);
          }
          return with(made_->cube)
              .bind("color_map", material_->color())
              .bind("normal_map", material_->normal())
              .bind("arm_map", material_->arm())
              .bind("place_map", *place_map_)
              .draw(kCubeVertices);
        })
        .and_then(shadows)
        .and_then([&] { return pieces(frame_.behind, all - frame_.behind); });
  }

  /** The look's own pictures and shapes on the GPU, the one before's gone. */
  [[nodiscard]] owl::gl::Result<void> wear() {
    if (worn_out_) {
      material_.reset();
      painter_.reset();
      worn_out_ = false;
    }
    const Look& look = lookAt(frame_.look);
    const QString pictures = QString::fromLatin1(look.pictures);
    if (!model_ && look.kind == Look::Kind::kSkin && !material_) {
      auto material = materialOf(pictures);
      if (!material) return std::unexpected(material.error());
      material_.emplace(std::move(*material));
    }
    if (model_ && !painter_) {
      const auto skin = [&]() -> ModelPainter::Skin {
        switch (look.kind) {
          case Look::Kind::kGlass:
            return frame_.shape;
          case Look::Kind::kSkin:
            return pictures;
          case Look::Kind::kModel:
            break;
        }
        return ModelPainter::Own{};
      };
      auto painter = ModelPainter::create(*model_, skin());
      if (!painter) return std::unexpected(painter.error());
      painter_.emplace(std::move(*painter));
    }
    return {};
  }

  [[nodiscard]] std::uint32_t pixels(qreal dp) const {
    return static_cast<std::uint32_t>(std::max(1, qRound(dp * frame_.pixels)));
  }

  /**
   * From the view, -1 to 1 and y up, to the window, through Qt's own
   * matrices. The depth goes: what is behind the eye is cut by its w.
   */
  QMatrix4x4 clipFromView(const RenderState& state) const {
    const auto x = static_cast<float>(frame_.size.width()) / 2;
    const auto y = static_cast<float>(frame_.size.height()) / 2;
    const QMatrix4x4 item_from_view{x, 0,  0, x,  //
                                    0, -y, 0, y,  //
                                    0, 0,  0, 0,  //
                                    0, 0,  0, 1};
    return *state.projectionMatrix() * *matrix() * item_from_view;
  }

  void fail(const owl::gl::Error& error) {
    qWarning().noquote() << "owl3d: not drawn:"
                         << QString::fromStdString(error.report());
    failed_ = true;
    releaseResources();
    refused_();
  }

  std::function<void()> refused_;
  std::function<void(QString, std::uint32_t)> told_;
  Frame frame_;
  std::shared_ptr<const Model> model_; /**< None for the cube. */
  std::shared_ptr<const Environment> place_;
  std::optional<Made> made_;
  std::optional<Material> material_;
  std::optional<ModelPainter> painter_;
  std::optional<owl::gl::Texture> place_map_;
  std::optional<Behind> behind_;
  /** material_ and painter_ are another look's. */
  bool worn_out_ = false;
  /** place_map_ is another place's. */
  bool stale_ = false;
  bool failed_ = false;
};

}  // namespace

CubeView::CubeView(QQuickItem* parent)
    : QQuickItem(parent),
      world_(QRandomGenerator::global()->generate()),
      night_(darkAt(QTime::currentTime().hour())) {
  setFlag(ItemHasContents);
  connect(Quality::instance(), &Quality::changed, this, &QQuickItem::update);
  goThere();
}

void CubeView::goThere() {
  pool_.start([this, night = night_] {
    const std::shared_ptr<const Environment> place =
        readPlace(night ? kNight : kDay);
    QMetaObject::invokeMethod(
        this,
        [this, night, place] {
          if (night != night_) return;  // Changed again meanwhile.
          if (!place) return refuse("the place can't be read");
          place_ = place;
          update();
          emit readyChanged();
        },
        Qt::QueuedConnection);
  });
}

void CubeView::refuse(const char* why) {
  qWarning() << "owl3d:" << why;
  refused_ = true;
  findOut();
}

void CubeView::setNight(bool night) {
  if (night == night_) return;
  night_ = night;
  goThere();
  emit nightChanged();
}

QStringList CubeView::looks() {
  QStringList names;
  std::ranges::transform(kLooks, std::back_inserter(names),
                         [](const Look& look) { return tr(look.name); });
  return names;
}

void CubeView::setLook(int look) {
  if (look == look_ || look < 0 ||
      std::cmp_greater_equal(look, kLooks.size())) {
    return;
  }
  look_ = look;
  bring();
  emit lookChanged();
}

bool CubeView::shaped() const {
  return lookAt(look_).kind != Look::Kind::kModel;
}

QStringList CubeView::shapes() { return shapeNames(); }

void CubeView::setShape(int shape) {
  if (shape == shape_ || shape < 0 ||
      std::cmp_greater_equal(shape, kShapes.size())) {
    return;
  }
  shape_ = shape;
  bring();
  emit shapeChanged();
}

void CubeView::bring() {
  const Look& look = lookAt(look_);
  const bool model = look.kind == Look::Kind::kModel;
  const Shape shape =
      model ? Shape::kCube : kShapes.at(static_cast<std::size_t>(shape_));
  if (!model && shape == Shape::kCube) return show({.look = look_});
  if (!model && shown_.shape == shape) {
    return show({.look = look_, .shape = shape, .model = shown_.model});
  }
  // What is there stays until this one is read or made.
  pool_.start([this, look = look_, asked = shape_, model, shape,
               name = QString::fromLatin1(look.pictures)] {
    const std::shared_ptr<const Model> made =
        model ? readModelOf(QStringLiteral(":/demo/") + name +
                            QStringLiteral(".owl3"))
              : std::make_shared<const Model>(modelOf(shape));
    QMetaObject::invokeMethod(
        this,
        [this, look, asked, shape, made] {
          // Changed again meanwhile: that one is on its way.
          if (look != look_ || asked != shape_) return;
          if (!made) return refuse("the model can't be read");
          show({.look = look, .shape = shape, .model = made});
        },
        Qt::QueuedConnection);
  });
}

void CubeView::show(Shown shown) {
  shown_ = std::move(shown);
  // The model keeps its skin alive.
  world_.setSolid(shown_.model ? std::shared_ptr<const Solid>(
                                     shown_.model, &shown_.model->skin)
                               : nullptr);
  update();
}

bool CubeView::settled() const {
  return shown_.look == look_ &&
         (!shaped() ||
          shown_.shape == kShapes.at(static_cast<std::size_t>(shape_)));
}

void CubeView::advance(qreal seconds) {
  world_.step(static_cast<float>(seconds));
  update();
}

void CubeView::grab() { world_.grab(); }

void CubeView::letGo() { world_.letGo(); }

void CubeView::turnBy(qreal x, qreal y) { world_.turnBy({x, y}); }

void CubeView::pinchBy(qreal scale, qreal degrees) {
  world_.pinchBy(scale, degrees);
}

void CubeView::geometryChange(const QRectF& now, const QRectF& before) {
  world_.setView(now.size());
  update();
  QQuickItem::geometryChange(now, before);
}

void CubeView::itemChange(ItemChange change, const ItemChangeData& value) {
  if (change == ItemSceneChange) {
    if (value.window != nullptr) {
      // Which API draws is only sure once it does.
      connect(value.window, &QQuickWindow::sceneGraphInitialized, this,
              &CubeView::findOut, Qt::QueuedConnection);
    }
    QMetaObject::invokeMethod(this, &CubeView::findOut, Qt::QueuedConnection);
  }
  QQuickItem::itemChange(change, value);
}

void CubeView::findOut() {
  const bool drawn = !refused_ && window() != nullptr &&
                     window()->rendererInterface()->graphicsApi() ==
                         QSGRendererInterface::OpenGL;
  if (drawn == drawn_) return;
  drawn_ = drawn;
  update();
  emit drawnChanged();
}

QSGNode* CubeView::updatePaintNode(QSGNode* old, UpdatePaintNodeData*) {
  if (!drawn_ || !ready() || size().isEmpty()) {
    delete old;
    return nullptr;
  }
  auto* node = static_cast<CubeNode*>(old);
  if (node == nullptr) {
    // From the render thread, long after this: only what outlives both.
    const auto here = [self = QPointer<CubeView>(this)](auto what) {
      QMetaObject::invokeMethod(
          QCoreApplication::instance(),
          [self, what] {
            if (self) what(self.data());
          },
          Qt::QueuedConnection);
    };
    node = new CubeNode(
        [here] {
          here([](CubeView* view) {
            view->refused_ = true;
            view->findOut();
          });
        },
        [here](const QString& driver, std::uint32_t most_samples) {
          here([driver, most_samples](CubeView* view) {
            Quality::instance()->setMostSamples(most_samples);
            view->driver_ = driver;
            emit view->driverChanged();
          });
        });
  }
  Frame frame = frameOf(world_, *place_, size(), shown_.look,
                        shown_.model.get(), *Quality::instance());
  frame.pixels = window()->effectiveDevicePixelRatio();
  frame.shape = shown_.shape;
  node->set(frame, shown_.model, place_);
  return node;
}

}  // namespace owl3d

#include "moc_cubeview.cpp"  // IWYU pragma: keep
