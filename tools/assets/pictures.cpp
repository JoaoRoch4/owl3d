// SPDX-License-Identifier: BSD-3-Clause

#include "pictures.h"

#include <owl/image/decoder.h>
#include <owl/texture/texture.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <iostream>
#include <thread>
#include <utility>

namespace {

using owl::image::Rect;
using owl::texture::Gpu;
using owl::texture::KtxImg;

/** astcenc's: thorough, and still seconds. */
constexpr int kEffort = 98;
constexpr int kZstd = 22;

std::unexpected<std::string> failed(const std::filesystem::path& path) {
  return std::unexpected(path.string() + ": " + std::strerror(errno));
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
    std::span<const std::byte> file) {
  const auto decoder = owl::image::open(file);
  if (!decoder) return std::unexpected(decoder.error().message);
  const owl::image::Size size = (*decoder)->size();
  auto pixels = (*decoder)->read(
      Rect{.x = 0, .y = 0, .width = size.width, .height = size.height}, size);
  if (!pixels) return std::unexpected(pixels.error().message);
  return std::move(*pixels);
}

std::expected<void, std::string> writeTexture(
    const std::filesystem::path& path, const owl::image::Pixels& pixels) {
  const auto cores = static_cast<int>(std::thread::hardware_concurrency());
  const auto blocks = owl::texture::compress(pixels, Gpu::kAstc8x8,
                                             std::max(cores, 1), kEffort);
  if (!blocks) {
    return std::unexpected(path.string() + ": " + blocks.error().message);
  }
  const auto file = KtxImg::store(*blocks, kZstd);
  if (!file) {
    return std::unexpected(path.string() + ": " + file.error().message);
  }
  return writeFile(path, file->bytes());
}
