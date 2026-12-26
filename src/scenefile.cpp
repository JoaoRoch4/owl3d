// SPDX-License-Identifier: BSD-3-Clause

#include "scenefile.h"

#include <owl/blend/blendscene.h>
#include <owl/model/fromblend.h>

#include <QBuffer>
#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QList>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "ziparchive.h"

namespace owl3d {

namespace {

using owl::blend::BlendScene;
using owl::math::affine;
using owl::math::vec3;
using owl::model::Bytes;
using owl::model::Scene;

/** No larger: it is read whole, and a phone's memory is everyone's. */
constexpr std::uint64_t kMostBytes = std::uint64_t{512} << 20U;
/** All of a .blend's pictures together, on the GPU and off it. */
constexpr std::size_t kPixelBytes = std::size_t{128} << 20U;
constexpr int kLargest = 2048;
constexpr int kSmallest = 256;

constexpr const char* kModified =
    QT_TRANSLATE_NOOP("owl3d::SceneFile", "modifier %1");
constexpr const char* kNoReader = QT_TRANSLATE_NOOP(
    "owl3d::SceneFile", "the app can't read this kind of picture");
constexpr const char* kNoPicture =
    QT_TRANSLATE_NOOP("owl3d::SceneFile", "not in the file");

/** What the models are: 3.2 units long, their corners within the sun's
 * picture (ModelPainter). */
constexpr float kLongest = 3.2F;
constexpr float kToCorner = 2.1F;

QString tr(const char* text) {
  return QCoreApplication::translate("owl3d::SceneFile", text);
}

std::unexpected<QString> refused(const char* why) {
  return std::unexpected(tr(why));
}

/** What of a .blend isn't there, as owl-stl says it ("fence: modifier
 * Array"), in the user's language. */
QString said(const std::string& lack) {
  constexpr std::array kKnown{
      QT_TRANSLATE_NOOP("owl3d::SceneFile", "text"),
      QT_TRANSLATE_NOOP("owl3d::SceneFile", "curve"),
      QT_TRANSLATE_NOOP("owl3d::SceneFile", "surface"),
      QT_TRANSLATE_NOOP("owl3d::SceneFile", "volume"),
      QT_TRANSLATE_NOOP("owl3d::SceneFile", "in another file"),
      QT_TRANSLATE_NOOP("owl3d::SceneFile", "a light that is no sun")};
  const QString whole = QString::fromStdString(lack);
  const qsizetype end = whole.lastIndexOf(u": ");
  if (end < 0) return whole;
  const QString what = whole.mid(end + 2);
  const auto known = std::ranges::find_if(
      kKnown, [&](const char* one) { return what == QLatin1StringView(one); });
  if (known != kKnown.end()) return whole.first(end + 2) + tr(*known);
  constexpr QLatin1StringView kModifier{"modifier "};
  if (!what.startsWith(kModifier)) return whole;
  return whole.first(end + 2) +
         tr(kModified).arg(what.sliced(kModifier.size()));
}

std::span<const std::byte> bytesOf(const QByteArray& file) {
  return std::as_bytes(std::span(file));
}

/** The files around the .blend: whole, by their path from its folder; empty if
 * there is none. */
using Beside = std::function<QByteArray(const QString&)>;

std::shared_ptr<const Exhibit> exhibitOf(Scene scene) {
  // Finer would take a phone long.
  constexpr owl::model::SolidDetail kFine{.cells = 40, .ways = 8};
  const auto box = scene.box();
  if (!box) return nullptr;
  const vec3 half = box->half();
  const float longest = 2 * std::max({half.x, half.y, half.z});
  if (!(longest > 0)) return nullptr;
  const float scale = std::min(kLongest / longest, kToCorner / length(half));
  const vec3 middle = box->middle();
  auto grid =
      scene.solid ? std::exchange(scene.solid, {}) : solidOf(scene, kFine);
  if (!grid) {
    // All of it is glass: nothing to land on, far from everything.
    grid = Solid::Grid{.size = {2, 2, 2},
                       .first = box->low,
                       .cell = longest,
                       .away = std::vector<float>(8, longest)};
  }
  grid->first = (grid->first - middle) * scale;
  grid->cell *= scale;
  for (float& away : grid->away) away *= scale;
  return std::make_shared<const Exhibit>(Exhibit{
      .scene = std::move(scene),
      .placed =
          affine{.x = {scale, 0, 0}, .y = {0, scale, 0}, .z = {0, 0, scale}} *
          affine{.at = middle * -1.0F},
      .skin = Solid(std::move(*grid))});
}

OpenedResult openOwl3(const QByteArray& file, const QString& name) {
  const auto bytes = bytesOf(file);
  const auto wrong = [](const owl::model::Error& error) {
    return QString::fromStdString(error.message);
  };
  if (!Scene::looksLike(bytes)) {
    return Model::read(bytes)
        .transform([&](Model model) {
          return Opened{.name = name,
                        .body = std::make_shared<const Model>(std::move(model)),
                        .lacks = {}};
        })
        .transform_error(wrong);
  }
  auto scene = Scene::read(bytes);
  if (!scene) return std::unexpected(wrong(scene.error()));
  auto exhibit = exhibitOf(std::move(*scene));
  if (!exhibit)
    return refused(QT_TRANSLATE_NOOP("owl3d::SceneFile", "It is empty"));
  return Opened{.name = name, .body = std::move(exhibit), .lacks = {}};
}

/** A picture's pixels, no larger than side. */
owl::model::PixelsResult pixelsOf(const QByteArray& file, int side) {
  QBuffer buffer;
  buffer.setData(file);
  QImageReader reader(&buffer);
  const QSize whole = reader.size();
  if (whole.width() > side || whole.height() > side) {
    reader.setScaledSize(whole.scaled(side, side, Qt::KeepAspectRatio));
  }
  const QImage image = reader.read().convertToFormat(QImage::Format_RGBA8888);
  if (image.isNull()) {
    return std::unexpected(
        owl::model::Error{.message = tr(kNoReader).toStdString()});
  }
  owl::model::Pixels made{.width = static_cast<std::uint32_t>(image.width()),
                          .height = static_cast<std::uint32_t>(image.height()),
                          .rgba = {}};
  const auto row = static_cast<std::size_t>(image.width()) * 4;
  made.rgba.reserve(row * static_cast<std::size_t>(image.height()));
  for (int y = 0; y < image.height(); ++y) {
    const auto line = std::as_bytes(std::span(image.constScanLine(y), row));
    made.rgba.insert(made.rgba.end(), line.begin(), line.end());
  }
  return made;
}

/** An EXR, which the app has no reader for: the same picture as another kind,
 * if that is beside it. */
QByteArray fileOf(const owl::blend::Picture& picture, const Beside& beside) {
  if (!picture.packed.empty()) {
    const auto chars = picture.packed;
    QByteArray whole(static_cast<qsizetype>(chars.size()), Qt::Uninitialized);
    std::ranges::copy(chars, std::as_writable_bytes(std::span(whole)).begin());
    return whole;
  }
  QString path = QString::fromStdString(picture.path);
  path.replace(u'\\', u'/');
  if (path.startsWith(u"//")) path.remove(0, 2);
  const QFileInfo info(path);
  if (info.suffix().compare(u"exr", Qt::CaseInsensitive) != 0) {
    return beside(path);
  }
  const QString stem = info.path() + u'/' + info.completeBaseName();
  for (const char* const kind : {".png", ".jpg", ".jpeg"}) {
    const QByteArray other = beside(stem + QLatin1StringView(kind));
    if (!other.isEmpty()) return other;
  }
  return beside(path);
}

OpenedResult openBlend(const QByteArray& file, const QString& name,
                       const Beside& beside) {
  const auto bytes = bytesOf(file);
  const auto from = BlendScene::open(Bytes(bytes.begin(), bytes.end()));
  if (!from)
    return std::unexpected(QString::fromStdString(from.error().message));
  // As large as all of them fit, with their smaller levels, a third more.
  int side = kLargest;
  const auto needed = [&] {
    const auto texels =
        static_cast<std::size_t>(side) * static_cast<std::size_t>(side);
    return from->pictures().size() * texels * 4 * 4 / 3;
  };
  while (side > kSmallest && needed() > kPixelBytes) side /= 2;
  auto made = owl::model::sceneOf(
      *from, {.read = [&](const owl::blend::Picture& picture) {
        const QByteArray found = fileOf(picture, beside);
        if (found.isEmpty()) {
          return owl::model::PixelsResult(std::unexpected(
              owl::model::Error{.message = tr(kNoPicture).toStdString()}));
        }
        return pixelsOf(found, side);
      }});
  auto exhibit = exhibitOf(std::move(made.scene));
  if (!exhibit)
    return refused(QT_TRANSLATE_NOOP("owl3d::SceneFile", "It is empty"));
  Opened opened{.name = name, .body = std::move(exhibit), .lacks = {}};
  for (const std::string& lack : made.lacks) {
    opened.lacks.push_back(said(lack));
  }
  return opened;
}

OpenedResult openKnown(const QByteArray& file, const QString& name,
                       const Beside& beside) {
  const auto bytes = bytesOf(file);
  if (Scene::looksLike(bytes) || Model::looksLike(bytes)) {
    return openOwl3(file, name);
  }
  return openBlend(file, name, beside);
}

OpenedResult openZip(const QByteArray& file) {
  const auto zip = ZipArchive::open(bytesOf(file));
  if (!zip) {
    return refused(
        QT_TRANSLATE_NOOP("owl3d::SceneFile", "It is a broken .zip"));
  }
  const auto& entries = zip->entries();
  const auto pathOf = [](const ZipArchive::Entry& entry) {
    return QDir::cleanPath(QString::fromUtf8(entry.name));
  };
  const auto whole = [&](const ZipArchive::Entry& entry) {
    const auto bytes = zip->read(entry, kMostBytes);
    QByteArray made;
    if (bytes) {
      made.resize(static_cast<qsizetype>(bytes->size()));
      std::ranges::copy(*bytes,
                        std::as_writable_bytes(std::span(made)).begin());
    }
    return made;
  };
  const auto scene = std::ranges::find_if(entries, [&](const auto& entry) {
    const QString path = pathOf(entry);
    // Beside each file, a Mac puts one of its own.
    return !path.startsWith(u"__MACOSX") &&
           (path.endsWith(u".owl3", Qt::CaseInsensitive) ||
            path.endsWith(u".blend", Qt::CaseInsensitive));
  });
  if (scene == entries.end()) {
    return refused(QT_TRANSLATE_NOOP("owl3d::SceneFile",
                                     "There is no .owl3 nor .blend in it"));
  }
  const QFileInfo where(pathOf(*scene));
  const Beside beside = [&](const QString& path) -> QByteArray {
    const QString wanted = QDir::cleanPath(where.path() + u'/' + path);
    auto found = std::ranges::find(entries, wanted, pathOf);
    // Moved since: by its name.
    if (found == entries.end()) {
      found = std::ranges::find(entries, QFileInfo(path).fileName(),
                                [&](const auto& entry) {
                                  return QFileInfo(pathOf(entry)).fileName();
                                });
    }
    return found != entries.end() ? whole(*found) : QByteArray();
  };
  return openKnown(whole(*scene), where.completeBaseName(), beside);
}

}  // namespace

OpenedResult openFile(const QString& path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly))
    return std::unexpected(file.errorString());
  if (std::cmp_greater(file.size(), kMostBytes)) {
    return refused(QT_TRANSLATE_NOOP("owl3d::SceneFile", "It is too large"));
  }
  const QByteArray whole = file.readAll();
  if (whole.startsWith("PK\x03\x04")) return openZip(whole);
  const QFileInfo info(path);
  return openKnown(whole, info.completeBaseName(), [&](const QString& other) {
    // Nothing but the .blend itself, on Android.
    QFile found(info.dir().filePath(other));
    return std::cmp_less_equal(found.size(), kMostBytes) &&
                   found.open(QIODevice::ReadOnly)
               ? found.readAll()
               : QByteArray();
  });
}

}  // namespace owl3d
