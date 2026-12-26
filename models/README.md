# The models

`owl-assets model` makes these files from a glTF: change the source, not them.

Each is one `.owl3` file (the user, 2026-12-26: "Tem como compilar um modelo
completo para só 1 arquivo?", "Nomeia owl3"), with all of the model in it:

- the triangles, with their normals, tangents, UVs and opacity;
- how far each point around them is from the skin, for the confetti to land on;
- three pictures, each a KTX2 file in ASTC 8x8: the color; the normals; and
  ambient occlusion (baked by the tool), roughness and metalness in one.

The order of the bytes: owl-stl, `tools/assets/README.md`.

All from Poly Haven, CC0 (https://polyhaven.com/license), with 2K pictures, and
credited in the app: Settings, Credits.

| Name | From Poly Haven | By | Triangles |
|---|---|---|---|
| `compressor` | [Old Military Compressor](https://polyhaven.com/a/old_military_compressor) | Brian Speight | 79,042 |
| `chest` | [Treasure Chest](https://polyhaven.com/a/treasure_chest) | Rico Cilliers | 103,330 |
| `lantern` | [Lantern 01](https://polyhaven.com/a/Lantern_01) | Rajil Jose Macatangay | 33,902 |
| `ukulele` | [Ukulele 01](https://polyhaven.com/a/Ukulele_01) | Joseph Burgan | 8,912 |
| `moviecamera` | [Vintage Video Camera](https://polyhaven.com/a/vintage_video_camera) | James Ray Cock, Jenelle van Heerden | 18,682 |
| `barrel` | [Barrel 01](https://polyhaven.com/a/Barrel_01) | Jorge Camacho | 2,682 |

The user sent the compressor on 2026-12-26 as a `.blend`, and asked for the
others the same day ("Baixa alguns modelos 3d"): they are Poly Haven's glTFs,
joined into one mesh in Blender, with their pictures in EXR.

## How they are made

By owl-stl's `owl-assets`, on a computer (its `tools/assets/README.md` says how,
from Blender too):

```sh
export QT_HOST=/opt/Qt/6.12.1/gcc_64
cmake --preset desktop -DOWL3D_TOOLS=ON
cmake --build build/desktop --target owl-assets owl-textures
build/desktop/_deps/owlstl-build/tools/assets/owl-assets model lantern.gltf models/lantern
```

A new model also needs a line in `kLooks` (`src/cubeview.cpp`), its name in
`i18n/owl3d_pt_BR.ts`, its author in the table above and in the app's credits
(`qml/CreditsPage.qml`), and a row of `tests/tst_model.cpp`.
