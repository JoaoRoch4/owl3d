// SPDX-License-Identifier: BSD-3-Clause

#ifndef PICTURES_H
#define PICTURES_H

#include <owl/image/image.h>

#include <cstddef>
#include <expected>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

/** A file's bytes, or why they can't be read. */
std::expected<std::vector<std::byte>, std::string> readFile(
    const std::filesystem::path& path);

/** Writes bytes to path and says so. */
std::expected<void, std::string> writeFile(const std::filesystem::path& path,
                                           std::span<const std::byte> bytes);

/** A picture's pixels, read by libjpeg or libpng (owl::image). */
std::expected<owl::image::Pixels, std::string> readPicture(
    std::span<const std::byte> file);

/**
 * pixels and their smaller levels as a KTX2 file in ASTC 8x8 (owl::texture;
 * the user, 2026-12-26: "Usa 8x8"): 2 bits a pixel, which the GPU keeps as
 * they are. The file has the first row on top, as the picture.
 */
std::expected<void, std::string> writeTexture(const std::filesystem::path& path,
                                              const owl::image::Pixels& pixels);

#endif  // PICTURES_H
