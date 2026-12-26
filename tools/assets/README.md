# The app's textures, models and shaders

What the app carries is made here, on a computer, and committed: neither the
phone nor the cloud needs any of this.

```sh
export QT_HOST=/opt/Qt/6.12.1/gcc_64
cmake --preset desktop -DOWL3D_TOOLS=ON
cmake --build build/desktop --target owl3d-assets owl3d-textures
cd build/desktop/tools/assets
```

It needs libjpeg, libpng, OpenEXR (`libopenexr-dev`) and, for the shaders,
`slangc` on the PATH (the Vulkan SDK has it).

| Command | What it makes |
|---|---|
| `owl3d-textures <picture>... [-o <folder>] [--light \| --float]` | Only textures: each `.jpg`, `.png` or `.exr` as a `.ktx2` in ASTC 8x8, with its smaller levels. `--light`: the EXR is colors in linear light. `--float`: the EXR whole, in half floats, for a sky's light (32 times the memory) |
| `owl3d-assets model <model.gltf> <out/name>` | `name.owl3`: the triangles, the textures and what the confetti lands on, in one file |
| `owl3d-assets material <any.gltf> <out/name> <heights.png> <relief>` | A material's three textures |
| `owl3d-assets unpack <file.owl3 or .ktx2> <out/name>` | Its pictures as PNG again, or as EXR if the name ends in `.exr` |
| `owl3d-assets shaders <folder> <out folder>` | The `.slang` files as OpenGL ES 3.1 |

The app's own, from the repository's root:

```sh
owl3d-assets model compressor.gltf models/compressor
owl3d-assets material brick.gltf textures/brick brick_disp.png 0.1
owl3d-assets shaders shaders/slang shaders
```

To look at a texture: `owl-ktx2-view` (owl-stl, `tools/ktx2-view`).

## Pictures in EXR

Take them in EXR where there is one (the user, 2026-12-26: "é para usar EXR").
Poly Haven's JPEGs lose much of the normals: out of the ukulele's, ASTC 8x8 is
2.6° off on average, and out of the EXR, 1.2°. A glTF can't name an EXR, so the
tool reads the one of the same name beside each picture: put
`Ukulele_01_nor_gl_2k.exr` next to `Ukulele_01_nor_gl_2k.jpg`.

Its numbers are taken as they are, the colors' too: Poly Haven's are already in
the screen's curve, the same as the JPEG's. An EXR may also have what the JPEG
can't, how see-through the glass is.

## From Blender

The tool reads a glTF of one mesh, with normals, tangents, UVs and pictures.

1. Join the objects into one mesh (Ctrl+J).
2. Add a **Triangulate** modifier: without it Blender writes no tangents for
   faces of more than four corners.
3. File > Export > glTF 2.0, with format **glTF Separate**, **Apply
   Modifiers** and **Data > Mesh > Tangents**.

A model is put in the middle of the world and made 3.2 units long (the cube is
2 wide). What its material says is see-through (`alphaMode` `BLEND`) is drawn
last, and casts no shadow. How opaque it is comes from
the color's alpha; with a JPEG, which has none, it is made 18 %.

A new material or model also needs a line in `kLooks` (`src/cubeview.cpp`), its
name in `i18n/owl3d_pt_BR.ts`, and its author in `textures/README.md` or
`models/README.md` and in the app's credits (`qml/CreditsPage.qml`). A model is
also a row of `tests/tst_model.cpp`.

## How it is made

| File | What it does |
|---|---|
| `gltf` | Reads the glTF |
| `bake` | The ambient occlusion, of a mesh by rays and of a wall by its heights, and the distances the confetti lands by |
| `pictures` | Reads JPEG, PNG and EXR (`owl::image`) and writes KTX2 (`owl::texture`), and back |
| `main.cpp` | `owl3d-assets`; `textures.cpp` is `owl3d-textures` |

`tests/tst_assets.cpp` tests `gltf` and `bake`; `tests/tst_exr.cpp`, only with
`OWL3D_TOOLS`, the EXR and PNG of `owl::image`.
