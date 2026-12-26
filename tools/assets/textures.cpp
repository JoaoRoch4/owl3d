// SPDX-License-Identifier: BSD-3-Clause

// owl3d-textures: pictures made the app's textures, and nothing else (the
// user, 2026-12-26: "Cria um executalvel separa pra quando for só comprimir
// as texturas"). README.md, in this folder, has examples.
//
//   owl3d-textures <picture>... [-o <folder>] [--light | --float]
//
// Each picture (JPEG, PNG or EXR) becomes a .ktx2 of the same name, beside it
// or in the folder. An EXR's numbers are taken as they are, as Poly Haven's
// are, the colors' too; with --light they are colors in linear light. With
// --float they are kept whole, in half floats: for light brighter than white,
// as a sky's, since it takes 32 times the memory.

#include <filesystem>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "pictures.h"

int main(int argc, char* argv[]) {
  std::vector<std::filesystem::path> pictures;
  std::optional<std::filesystem::path> folder;
  const std::span words(argv, static_cast<std::size_t>(argc));
  auto values = owl::image::ExrValues::kNumbers;
  bool floats = false;
  bool wrong = false;
  for (std::size_t i = 1; i < words.size(); ++i) {
    const std::string_view word = words[i];
    if (word == "-o" && i + 1 < words.size()) {
      folder = words[++i];
    } else if (word == "--light") {
      values = owl::image::ExrValues::kLight;
    } else if (word == "--float") {
      floats = true;
    } else if (word.starts_with('-')) {
      wrong = true;
    } else {
      pictures.emplace_back(word);
    }
  }
  if (wrong || pictures.empty()) {
    std::cerr
        << "owl3d-textures <picture>... [-o <folder>] [--light | --float]\n";
    return 2;
  }

  // One that fails doesn't stop the others.
  int failures = 0;
  for (const std::filesystem::path& picture : pictures) {
    std::filesystem::path to = picture;
    to.replace_extension(".ktx2");
    if (folder) to = *folder / to.filename();
    const auto made = [&](const std::vector<std::byte>& file) {
      return floats ? floatsOf(file)
                    : readPicture(file, values).and_then(&textureOf);
    };
    const auto done =
        readFile(picture)
            .and_then([&](const std::vector<std::byte>& file) {
              return made(file).transform_error([&](const std::string& why) {
                return picture.string() + ": " + why;
              });
            })
            .and_then([&](const std::vector<std::byte>& ktx2) {
              return writeFile(to, ktx2);
            });
    if (!done) {
      std::cerr << done.error() << '\n';
      ++failures;
    }
  }
  return failures == 0 ? 0 : 1;
}
