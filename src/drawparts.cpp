// SPDX-License-Identifier: BSD-3-Clause

#include "drawparts.h"

#include <QResource>
#include <algorithm>
#include <expected>
#include <span>
#include <utility>

namespace owl3d {

namespace {

/** A shader's text, each file it includes in the place of that line, and
 * the shape's number in shape_skin.glsl. */
std::string sourceOf(const QString& name, Shape shape) {
  const QString folder = QStringLiteral(":/shaders/");
  QByteArray text = bytesOf(folder + name);
  for (const char* part : {"cube_world.glsl", "shape_skin.glsl"}) {
    text.replace(QByteArray("#include \"") + part + '"',
                 bytesOf(folder + QString::fromLatin1(part)));
  }
  return text
      .replace("#define SHAPE 0",
               "#define SHAPE " + QByteArray::number(static_cast<int>(shape)))
      .toStdString();
}

}  // namespace

Vec4 vec4(QVector3D xyz, float w) { return {xyz.x(), xyz.y(), xyz.z(), w}; }

Mat4 mat4(const QMatrix4x4& from) {
  Mat4 to{};
  std::ranges::copy_n(from.constData(), 16, to.begin());
  return to;
}

QByteArray bytesOf(const QString& path) {
  return QResource(path).uncompressedData();
}

owl::gl::Result<Pipeline> pipelineOf(const QString& vertex,
                                     const QString& fragment,
                                     const owl::gl::DrawState& state,
                                     const std::string& name, Shape shape) {
  auto first = owl::gl::shader<owl::gl::Stage::vertex>::from_text(
      sourceOf(vertex, shape), vertex.toStdString());
  if (!first) return std::unexpected(first.error());
  auto second = owl::gl::shader<owl::gl::Stage::fragment>::from_text(
      sourceOf(fragment, shape), fragment.toStdString());
  if (!second) return std::unexpected(second.error());
  return Pipeline::create({.vertex = std::move(*first),
                           .fragment = std::move(*second),
                           .state = state,
                           .name = name});
}

namespace {

owl::gl::Result<Material> materialOf(std::span<const std::byte> color,
                                     std::span<const std::byte> normal,
                                     std::span<const std::byte> arm) {
  owl::pbr::Device<kApi> device;
  return Material::create(device, {.color = {.bytes = color},
                                   .normal = {.bytes = normal},
                                   .arm = {.bytes = arm}})
      .transform_error(&glError);
}

}  // namespace

owl::gl::Result<Material> materialOf(const QString& name) {
  const auto file = [&](const char* what) {
    return bytesOf(QStringLiteral(":/demo/") + name + '_' +
                   QString::fromLatin1(what) + QStringLiteral(".ktx2"));
  };
  const QByteArray color = file("color");
  const QByteArray normal = file("normal");
  const QByteArray arm = file("arm");
  const auto bytes = [](const QByteArray& ktx2) {
    return std::as_bytes(std::span(ktx2));
  };
  return materialOf(bytes(color), bytes(normal), bytes(arm));
}

owl::gl::Result<Material> materialOf(const owl::model::Pictures& pictures) {
  return materialOf(pictures.color, pictures.normal, pictures.arm);
}

owl::gl::Error glError(owl::pbr::Error error) {
  return {.kind = owl::gl::ErrorKind::Limit,
          .message = std::move(error.message)};
}

owl::pbr::Error pbrError(const owl::gl::Error& error) {
  return {.message = error.report()};
}

}  // namespace owl3d
