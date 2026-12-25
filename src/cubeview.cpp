// SPDX-License-Identifier: BSD-3-Clause

#include "cubeview.h"

#include <GLES3/gl32.h>
#include <owl/gl/gl.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QIODevice>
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
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "environment.h"
#include "pictures.h"

namespace owl3d {

struct Stone {
  Pyramid color;
  Pyramid normal;
  Pyramid arm;
};

namespace {

using Pipeline = owl::gl::pipeline<owl::gl::kind::graphics>;
using Vec4 = std::array<float, 4>;
using Mat4 = std::array<float, 16>;

/** cube_world.glsl's World, by std140. */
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
};
static_assert(sizeof(World) == 448 + 48 * CubeWorld::kPieces);
/** The least an OpenGL ES 3 driver holds in a block. */
static_assert(sizeof(World) <= 16384);

/** cube_piece.vert.gles's Draw. */
struct Draw {
  std::int32_t first;
  std::int32_t alone;
  std::array<std::int32_t, 2> unused;
};
static_assert(sizeof(Draw) == 16);

/** cube_cube.vert.gles's six faces of 11 by 11 quads. */
constexpr std::uint32_t kCubeVertices = 6 * 11 * 11 * 6;
constexpr std::uint32_t kQuadVertices = 6;

Vec4 vec4(QVector3D xyz, float w) { return {xyz.x(), xyz.y(), xyz.z(), w}; }

Mat4 mat4(const QMatrix4x4& from) {
  Mat4 to{};
  std::ranges::copy_n(from.constData(), 16, to.begin());
  return to;
}

QByteArray bytesOf(const QString& path) {
  QFile file(path);
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

/** A shader's text, cube_world.glsl in the place of its #include. */
std::string sourceOf(const QString& name) {
  const QString folder = QStringLiteral(":/shaders/");
  return bytesOf(folder + name)
      .replace("#include \"cube_world.glsl\"",
               bytesOf(folder + QStringLiteral("cube_world.glsl")))
      .toStdString();
}

/** On a thread of the pool; nullptr if a picture can't be read. */
std::shared_ptr<const Stone> readStone() {
  auto stone = std::make_shared<Stone>(Stone{
      .color = pyramidOf(QStringLiteral(":/demo/rock_color.jpg"), Kind::kColor),
      .normal =
          pyramidOf(QStringLiteral(":/demo/rock_normal.jpg"), Kind::kNumbers),
      .arm = pyramidOf(QStringLiteral(":/demo/rock_arm.jpg"), Kind::kNumbers)});
  if (stone->color.empty() || stone->normal.empty() || stone->arm.empty()) {
    return nullptr;
  }
  return stone;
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

/** The shaders of name; shape's vertices, where they aren't its own. */
owl::gl::Result<Pipeline> pipelineOf(const std::string& name,
                                     owl::gl::Cull cull,
                                     const std::string& shape = {}) {
  const auto file = [](const std::string& of, const char* stage) {
    return QString::fromStdString("cube_" + of + stage + ".gles");
  };
  auto vertex = owl::gl::shader<owl::gl::Stage::vertex>::from_text(
      sourceOf(file(shape.empty() ? name : shape, ".vert")), name + ".vert");
  if (!vertex) return std::unexpected(vertex.error());
  auto fragment = owl::gl::shader<owl::gl::Stage::fragment>::from_text(
      sourceOf(file(name, ".frag")), name + ".frag");
  if (!fragment) return std::unexpected(fragment.error());
  return Pipeline::create({.vertex = std::move(*vertex),
                           .fragment = std::move(*fragment),
                           .state = {.cull = cull, .blend = true},
                           .name = "cube " + name});
}

owl::gl::Result<owl::gl::Texture> textureOf(const Pyramid& pyramid) {
  std::vector<owl::gl::Level> levels;
  levels.reserve(pyramid.size());
  for (const Picture& level : pyramid) {
    levels.push_back({.width = level.width,
                      .height = level.height,
                      .bytes = std::as_bytes(std::span(level.texels))});
  }
  return owl::gl::Texture::create({.width = levels.front().width,
                                   .height = levels.front().height,
                                   .levels = levels});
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
  bool glass = false;
};

Frame frameOf(const CubeWorld& world, const Environment& place, QSizeF size,
              bool glass) {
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
                .pieces = {}},
      .view_from_world = world.clipFromWorld(),
      .glass = glass};
  std::ranges::transform(place.wall, frame.world.wall.begin(),
                         [](QVector3D term) { return vec4(term, 0); });
  const CubeWorld::Order order = world.order();
  frame.behind = static_cast<std::uint32_t>(order.behind);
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
 * (CubeWorld::order).
 */
class CubeNode final : public QSGRenderNode {
 public:
  /** refused: it can't be drawn here; told: the driver's name. */
  CubeNode(std::function<void()> refused, std::function<void(QString)> told)
      : refused_(std::move(refused)), told_(std::move(told)) {}
  ~CubeNode() override { releaseResources(); }
  CubeNode(const CubeNode&) = delete;
  CubeNode& operator=(const CubeNode&) = delete;

  void set(const Frame& frame, std::shared_ptr<const Stone> stone,
           std::shared_ptr<const Environment> place) {
    frame_ = frame;
    stone_ = std::move(stone);
    if (place != place_) stale_ = true;
    place_ = std::move(place);
    markDirty(DirtyMaterial);
  }

  void render(const RenderState* state) override {
    if (failed_ || !stone_ || !place_ || frame_.size.isEmpty()) return;
    if (const auto drawn = draw(*state); !drawn) fail(drawn.error());
  }

  /** The context goes, or the node does: GL's objects with it. */
  void releaseResources() override {
    behind_.reset();
    place_map_.reset();
    maps_.reset();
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
  /** The stone on the GPU. */
  struct Maps {
    owl::gl::Texture color;
    owl::gl::Texture normal;
    owl::gl::Texture arm;
  };
  /** The confetti behind the cube, for the glass to bend. */
  struct Behind {
    owl::gl::Texture picture;
    owl::gl::Target target;
  };

  static owl::gl::Result<Made> make() {
    if (const auto loaded = owl::gl::init(&proc); !loaded) {
      return std::unexpected(loaded.error());
    }
    auto ground = pipelineOf("ground", owl::gl::Cull::none);
    if (!ground) return std::unexpected(ground.error());
    auto piece = pipelineOf("piece", owl::gl::Cull::none);
    if (!piece) return std::unexpected(piece.error());
    auto cube = pipelineOf("cube", owl::gl::Cull::back);
    if (!cube) return std::unexpected(cube.error());
    auto glass = pipelineOf("glass", owl::gl::Cull::back, "cube");
    if (!glass) return std::unexpected(glass.error());
    auto shadow = pipelineOf("shadow", owl::gl::Cull::none);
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

  static owl::gl::Result<Maps> mapsOf(const Stone& stone) {
    auto color = textureOf(stone.color);
    if (!color) return std::unexpected(color.error());
    auto normal = textureOf(stone.normal);
    if (!normal) return std::unexpected(normal.error());
    auto arm = textureOf(stone.arm);
    if (!arm) return std::unexpected(arm.error());
    return Maps{.color = std::move(*color),
                .normal = std::move(*normal),
                .arm = std::move(*arm)};
  }

  /** Half the view's pixels are enough: the glass bends it anyway. */
  static owl::gl::Result<Behind> behindOf(std::uint32_t width,
                                          std::uint32_t height) {
    auto picture = owl::gl::Texture::create({.width = width, .height = height});
    if (!picture) return std::unexpected(picture.error());
    auto target = owl::gl::Target::create(*picture);
    if (!target) return std::unexpected(target.error());
    return Behind{.picture = std::move(*picture), .target = std::move(*target)};
  }

  /** Draws them there, and goes back to Qt's framebuffer. */
  owl::gl::Result<void> drawBehind(std::uint32_t width, std::uint32_t height) {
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

  owl::gl::Result<void> draw(const RenderState& state) {
    if (!made_) {
      auto made = make();
      if (!made) return std::unexpected(made.error());
      made_.emplace(std::move(*made));
      told_(words(GL_RENDERER) + QStringLiteral("\n") + words(GL_VERSION));
    }
    if (!maps_) {
      auto maps = mapsOf(*stone_);
      if (!maps) return std::unexpected(maps.error());
      maps_.emplace(std::move(*maps));
    }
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
    if (frame_.glass) {
      const auto half = [](qreal dp) {
        return static_cast<std::uint32_t>(std::max(1, qRound(dp)));
      };
      // Its dp: on a phone, half its pixels.
      const auto drawn =
          drawBehind(half(frame_.size.width()), half(frame_.size.height()));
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
    constexpr std::uint32_t kAll = CubeWorld::kPieces;
    return with(made_->ground)
        .bind("place_map", *place_map_)
        .draw(kQuadVertices)
        .and_then([&] { return pieces(0, frame_.behind); })
        .and_then([&] {
          if (frame_.glass) {
            return with(made_->glass)
                .bind("place_map", *place_map_)
                .bind("behind_map", behind_->picture)
                .draw(kCubeVertices);
          }
          return with(made_->cube)
              .bind("color_map", maps_->color)
              .bind("normal_map", maps_->normal)
              .bind("arm_map", maps_->arm)
              .bind("place_map", *place_map_)
              .draw(kCubeVertices);
        })
        .and_then([&] { return with(made_->shadow).draw(kQuadVertices, kAll); })
        .and_then([&] { return pieces(frame_.behind, kAll - frame_.behind); });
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
  std::function<void(QString)> told_;
  Frame frame_;
  std::shared_ptr<const Stone> stone_;
  std::shared_ptr<const Environment> place_;
  std::optional<Made> made_;
  std::optional<Maps> maps_;
  std::optional<owl::gl::Texture> place_map_;
  std::optional<Behind> behind_;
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
  goThere();
  pool_.start([this] {
    const std::shared_ptr<const Stone> stone = readStone();
    QMetaObject::invokeMethod(
        this,
        [this, stone] {
          if (!stone) return refuse("the stone can't be read");
          stone_ = stone;
          update();
          emit readyChanged();
        },
        Qt::QueuedConnection);
  });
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

void CubeView::setGlass(bool glass) {
  if (glass == glass_) return;
  glass_ = glass;
  update();
  emit glassChanged();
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
        [here](const QString& driver) {
          here([driver](CubeView* view) {
            view->driver_ = driver;
            emit view->driverChanged();
          });
        });
  }
  node->set(frameOf(world_, *place_, size(), glass_), stone_, place_);
  return node;
}

}  // namespace owl3d

#include "moc_cubeview.cpp"  // IWYU pragma: keep
