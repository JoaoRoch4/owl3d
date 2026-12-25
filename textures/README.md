# The demo's pictures

All from Poly Haven, CC0 (https://polyhaven.com/license). Credited in the app:
Settings, Credits.

## The places

HDRIs by Greg Zaal (https://gregzaal.com/), sent by the user on 2026-12-25 as
2K `.exr` files and made 1K `.hdr` ones by `make_hdr.py`, for `readHdr`
(`../src/environment.h`):

- `simons_town_rocks.hdr`, by day: https://polyhaven.com/a/simons_town_rocks
- `golden_bay.hdr`, by night: https://polyhaven.com/a/golden_bay

Another place: convert it, add it to `CMakeLists.txt`, and name it in
`src/cubeview.cpp`'s `kDay` or `kNight`.

## The stone: Dark Rock 02

By Amal Kumar, from Poly Haven (https://polyhaven.com/a/dark_rock_02), CC0: the
demo cube's stone, copied from vkl's cube
(`tests/examples/qml_cube/textures` of Upper-Level-Vulkan) and saved smaller.

- `rock_color.jpg`: the colour, sRGB.
- `rock_normal.jpg`: the normals, x along the face, y up it (GL's way).
- `rock_arm.jpg`: ambient occlusion (red), roughness (green), metalness (blue).
