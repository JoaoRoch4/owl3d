// SPDX-License-Identifier: BSD-3-Clause

#ifndef PICTURES_H
#define PICTURES_H

#include <owl/image/exr.h>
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

/**
 * A picture's pixels, read by libjpeg, libpng or OpenEXR (owl::image). values
 * is what an EXR holds, which it doesn't say; the others are already in 8 bits.
 */
std::expected<owl::image::Pixels, std::string> readPicture(
    std::span<const std::byte> file, owl::image::ExrValues values);

/**
 * pixels and their smaller levels as a KTX2 file in ASTC 8x8 (owl::texture;
 * the user, 2026-12-26: "Usa 8x8"): 2 bits a pixel, which the GPU keeps as
 * they are. The file has the first row on top, as the picture.
 */
std::expected<std::vector<std::byte>, std::string> textureOf(
    const owl::image::Pixels& pixels);

/**
 * An EXR file's pixels and their smaller levels as a KTX2 file in half floats,
 * for light brighter than white: 8 bytes a pixel on the GPU, 32 times
 * textureOf()'s.
 */
std::expected<std::vector<std::byte>, std::string> floatsOf(
    std::span<const std::byte> exr);

/**
 * A KTX2 file's largest level as a PNG file (the user, 2026-12-26: "Faz
 * descomprimir pra png"): what is left of the picture it was made from.
 */
std::expected<std::vector<std::byte>, std::string> pngOf(
    std::span<const std::byte> ktx2);
/** The same as an EXR file, with the same numbers; one of floatsOf()'s gives
 * its half floats back. */
std::expected<std::vector<std::byte>, std::string> exrOf(
    std::span<const std::byte> ktx2);

#endif  // PICTURES_H
