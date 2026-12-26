# The models

`owl3d-assets model` makes these files from a glTF (`../tools/assets`): change
the source, not them.

Each is one `.owl3` file (the user, 2026-12-26: "Tem como compilar um modelo
completo para só 1 arquivo?", "Nomeia owl3"), with all of the model in it:

- the triangles, with their normals, tangents, UVs and opacity;
- how far each point around them is from the skin, for the confetti to land on;
- three pictures, each a KTX2 file in ASTC 8x8: the color; the normals; and
  ambient occlusion (baked by the tool), roughness and metalness in one.

The order of the bytes: `../src/doc/model.md`.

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
joined into one mesh in Blender, with their pictures in EXR
(`../tools/assets/README.md`).
