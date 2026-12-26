// SPDX-License-Identifier: BSD-3-Clause

#include "pictures.h"

#include <owl/image/decoder.h>
#include <owl/image/write.h>
#include <owl/texture/texture.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <iostream>
#include <thread>
#include <utility>

namespace {

using owl::image::ExrImg;
using owl::image::ExrProcessing;
using owl::image::ExrTex;
using owl::image::ExrValues;
using owl::image::Pixels;
using owl::image::Rect;
using owl::texture::Gpu;
using owl::texture::KtxImg;
using owl::texture::KtxTex;

/** astcenc's: thorough, and still seconds. */
constexpr int kEffort = 98;
constexpr int kZstd = 22;

std::unexpected<std::string> failed(const std::filesystem::path& path) {
  return std::unexpected(path.string() + ": " + std::strerror(errno));
}

std::string messageOf(const owl::image::Error& error) { return error.message; }

std::vector<std::byte> copied(std::span<const std::byte> bytes) {
  return {bytes.begin(), bytes.end()};
}

/** A KTX2 file's largest level. */
std::expected<Pixels, std::string> pixelsOf(std::span<const std::byte> ktx2) {
  const auto file = KtxImg::read({ktx2.begin(), ktx2.end()});
  if (!file) return std::unexpected(file.error().message);
  const auto size = file->size();
  const auto texture =
      file->transcode(Gpu::kRgba8, std::max(size.width, size.height));
  if (!texture) return std::unexpected(texture.error().message);
  const owl::texture::Level& largest = texture->levels().front();
  auto pixels = Pixels::make(
      {static_cast<int>(largest.width), static_cast<int>(largest.height)});
  std::ranges::copy(largest.bytes, pixels.data.get());
  return pixels;
}

}  // namespace

std::expected<std::vector<std::byte>, std::string> readFile(
    const std::filesystem::path& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) return failed(path);
  std::vector<std::byte> bytes;
  for (char byte = 0; file.get(byte);) {
    bytes.push_back(static_cast<std::byte>(byte));
  }
  return bytes;
}

std::expected<void, std::string> writeFile(const std::filesystem::path& path,
                                           std::span<const std::byte> bytes) {
  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  for (const std::byte byte : bytes) file.put(std::to_integer<char>(byte));
  if (!file.flush()) return failed(path);
  std::cout << path.string() << ": " << bytes.size() / 1024 << " KiB\n";
  return {};
}

std::expected<owl::image::Pixels, std::string> readPicture(
    std::span<const std::byte> file, ExrValues values) {
  if (owl::image::ExrImg::looksLike(file)) {
    return owl::image::ExrImg::read({file.begin(), file.end()})
        .and_then([](const ExrImg& image) { return image.decode(); })
        .transform([&](const ExrTex& texture) {
          return ExrProcessing(values).pixels(texture);
        })
        .transform_error(&messageOf);
  }
  const auto decoder = owl::image::open(file);
  if (!decoder) return std::unexpected(decoder.error().message);
  const owl::image::Size size = (*decoder)->size();
  auto pixels = (*decoder)->read(
      Rect{.x = 0, .y = 0, .width = size.width, .height = size.height}, size);
  if (!pixels) return std::unexpected(pixels.error().message);
  return std::move(*pixels);
}

std::expected<std::vector<std::byte>, std::string> textureOf(
    const owl::image::Pixels& pixels) {
  const auto cores = static_cast<int>(std::thread::hardware_concurrency());
  const auto blocks = owl::texture::compress(pixels, Gpu::kAstc8x8,
                                             std::max(cores, 1), kEffort);
  if (!blocks) return std::unexpected(blocks.error().message);
  const auto file = KtxImg::store(*blocks, kZstd);
  if (!file) return std::unexpected(file.error().message);
  return copied(file->bytes());
}

std::expected<std::vector<std::byte>, std::string> floatsOf(
    std::span<const std::byte> exr) {
  const auto texture =
      ExrImg::read({exr.begin(), exr.end()}).and_then([](const ExrImg& image) {
        return image.decode();
      });
  if (!texture) return std::unexpected(texture.error().message);
  const auto file = owl::texture::floats(*texture).and_then(
      [](const KtxTex& levels) { return KtxImg::store(levels, kZstd); });
  if (!file) return std::unexpected(file.error().message);
  return copied(file->bytes());
}

std::expected<std::vector<std::byte>, std::string> pngOf(
    std::span<const std::byte> ktx2) {
  return pixelsOf(ktx2).and_then([](const Pixels& pixels) {
    return owl::image::toPng(pixels).transform_error(&messageOf);
  });
}

std::expected<std::vector<std::byte>, std::string> exrOf(
    std::span<const std::byte> ktx2) {
  const auto halves =
      KtxImg::read({ktx2.begin(), ktx2.end()}).and_then([](const KtxImg& file) {
        return file.transcode(Gpu::kRgba16f, 0);
      });
  if (halves) {
    return owl::texture::exrOf(*halves)
        .transform_error(
            [](const owl::texture::Error& error) { return error.message; })
        .and_then([](const ExrTex& texture) {
          return ExrImg::store(texture).transform_error(&messageOf);
        })
        .transform([](const ExrImg& image) { return copied(image.bytes()); });
  }
  return pixelsOf(ktx2).and_then([](const Pixels& pixels) {
    return ExrImg::store(ExrProcessing(ExrValues::kNumbers).texture(pixels))
        .transform([](const ExrImg& image) { return copied(image.bytes()); })
        .transform_error(&messageOf);
  });
}
