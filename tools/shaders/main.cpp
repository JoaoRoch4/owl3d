// SPDX-License-Identifier: BSD-3-Clause

// owl3d-shaders <folder of .slang> <out folder>: the shaders written in Slang
// as OpenGL ES 3.1's, for the phone, which has no Slang (README.md).

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <vkc/vkc.hpp>

namespace {

constexpr std::string_view kFirst = "// vkg 1\n";

/** text with who made it said under its first line, which vkg reads. */
std::string signed_(std::string text, const std::string& from) {
  if (text.starts_with(kFirst)) {
    text.insert(kFirst.size(), "// Made by owl3d-shaders from " + from +
                                   ": change that one.\n");
  }
  return text;
}

}  // namespace

int main(int argc, char* argv[]) {
  if (argc != 3) {
    std::cerr << "owl3d-shaders <folder of .slang> <out folder>\n";
    return 2;
  }
  const std::filesystem::path folder = argv[1];
  // 3.1: Android's emulator has no more.
  const auto built = vkc::build(
      folder, {.includes = {PBR_SHADERS}, .gles = true, .gles_version = 310});
  if (!built) {
    std::cerr << built.error().report() << '\n';
    return 1;
  }
  for (const auto& made : std::filesystem::directory_iterator(folder / "spv")) {
    if (made.path().extension() != ".gles") continue;
    // skins.slang's wallFragment: skins.slang.wallFragment.gles there,
    // skins.wallFragment.gles here.
    std::string name = made.path().filename().string();
    const std::size_t at = name.find(".slang");
    if (at == std::string::npos) continue;
    const std::string from = name.substr(0, at) + ".slang";
    name.erase(at, std::string_view(".slang").size());
    std::ifstream in(made.path(), std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    const std::filesystem::path to = std::filesystem::path(argv[2]) / name;
    std::ofstream out(to, std::ios::binary | std::ios::trunc);
    out << signed_(text, from);
    if (!in || !out.flush()) {
      std::cerr << to.string() << ": can't be written\n";
      return 1;
    }
    std::cout << to.string() << '\n';
  }
  return 0;
}
