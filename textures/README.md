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

## The materials

Three KTX2 files each, in ASTC 8x8 (2 bits a pixel, on the disk and on the
GPU), made by owl-stl's `owl-assets material` (how: `../models/README.md`): change
the source, not them.

- `name_color.ktx2`: the color, sRGB.
- `name_normal.ktx2`: the normals, x along the face, y up it (OpenGL's way).
- `name_arm.ktx2`: ambient occlusion (red, baked from the heights), roughness
  (green), height (blue, for the relief).

| Name | From Poly Haven | By | Relief |
|---|---|---|---|
| `brick` | [Broken Brick Wall](https://polyhaven.com/a/broken_brick_wall) | Amal Kumar | 0.1 |
| `checkered` | [Checkered Pavement Tiles](https://polyhaven.com/a/checkered_pavement_tiles) | Amal Kumar | 0.025 |
| `cliff` | [Marble Cliff 03](https://polyhaven.com/a/marble_cliff_03) | Amal Kumar | 0.12 |
| `herringbone` | [Herringbone Concrete Tile 03](https://polyhaven.com/a/herringbone_concrete_tile_03) | Charlotte Baglioni | 0.045 |
| `pavement` | [Brick Pavement 04](https://polyhaven.com/a/brick_pavement_04) | Charlotte Baglioni | 0.04 |
| `rock` | [Dark Rock 02](https://polyhaven.com/a/dark_rock_02) | Amal Kumar | 0.06 |
| `terracotta` | [Patterned Terracotta Tiling](https://polyhaven.com/a/patterned_terracotta_tiling) | Amal Kumar | 0.02 |
| `tiles` | [Floor Tiles 08](https://polyhaven.com/a/floor_tiles_08) | Rob Tuytel | 0.03 |
| `whitewashed` | [Whitewashed Brick](https://polyhaven.com/a/whitewashed_brick) | Charlotte Baglioni | 0.055 |
| `wood` | [Wooden Barrel](https://polyhaven.com/a/wooden_barrel) | Dimitrios Savva | 0.03 |

The relief is how deep the lowest crack is, in units, the cube being 2 wide.
The tool bakes the occlusion for it, so it is the same as `Look::relief` in
`src/cubeview.cpp`: change both.

The stone's are 1K, from vkl's cube (`tests/examples/qml_cube/textures` of
Upper-Level-Vulkan), with its heights from Poly Haven; the others are 2K, sent
by the user on 2026-12-26 as `.blend` files (`cliff` and `wood` in 4K, made 2K).

A new material also needs a line in `kLooks` (`src/cubeview.cpp`), its name in
`i18n/owl3d_pt_BR.ts`, and its author in the table above and in the app's credits
(`qml/CreditsPage.qml`).
