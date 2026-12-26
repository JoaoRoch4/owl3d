// SPDX-License-Identifier: BSD-3-Clause

#include "drawparts.h"

#include <QResource>
#include <algorithm>
#include <expected>
#include <span>
#include <utility>

namespace owl3d {

namespace {

/** A shader's text, cube_world.glsl in the place of its #include. */
std::string sourceOf(const QString& name) {
  const QString folder = QStringLiteral(":/shaders/");
  QByteArray text = bytesOf(folder + name);
  return text
      .replace("#include \"cube_world.glsl\"",
               bytesOf(folder + QStringLiteral("cube_world.glsl")))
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
                                     const std::string& name) {
  auto first = owl::gl::shader<owl::gl::Stage::vertex>::from_text(
      sourceOf(vertex), vertex.toStdString());
  if (!first) return std::unexpected(first.error());
  auto second = owl::gl::shader<owl::gl::Stage::fragment>::from_text(
      sourceOf(fragment), fragment.toStdString());
  if (!second) return std::unexpected(second.error());
  return Pipeline::create({.vertex = std::move(*first),
                           .fragment = std::move(*second),
                           .state = state,
                           .name = name});
}

owl::gl::Result<Material> materialOf(const QString& name) {
  const auto file = [&](const char* what) {
    return bytesOf(QStringLiteral(":/demo/") + name + '_' +
                   QString::fromLatin1(what) + QStringLiteral(".ktx2"));
  };
  const QByteArray color = file("color");
  const QByteArray normal = file("normal");
  const QByteArray arm = file("arm");
  const auto picture = [](const QByteArray& ktx2) {
    return owl::pbr::Picture{.bytes = std::as_bytes(std::span(ktx2))};
  };
  owl::pbr::Device<kApi> device;
  return Material::create(device, {.color = picture(color),
                                   .normal = picture(normal),
                                   .arm = picture(arm)})
      .transform_error(&glError);
}

owl::gl::Error glError(owl::pbr::Error error) {
  return {.kind = owl::gl::ErrorKind::Limit,
          .message = std::move(error.message)};
}

owl::pbr::Error pbrError(const owl::gl::Error& error) {
  return {.message = error.report()};
}

}  // namespace owl3d
