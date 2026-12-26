# The model

`owl3d-assets model` makes these files from a glTF (`../tools/assets`): change
the source, not them.

| File | What it is |
|---|---|
| `compressor.mesh` | The triangles, and how far each point around them is from the skin, for the confetti to land on (`../src/model.h`) |
| `compressor_color.ktx2` | The color, sRGB |
| `compressor_normal.ktx2` | The normals, x along the picture, y up it (OpenGL's way) |
| `compressor_arm.ktx2` | Ambient occlusion (red, baked by the tool), roughness (green), metalness (blue) |

**Old Military Compressor**, by Brian Speight, from Poly Haven
(https://polyhaven.com/a/old_military_compressor), CC0
(https://polyhaven.com/license): 79,042 triangles, sent by the user on
2026-12-26 as a 2K `.blend`. Credited in the app: Settings, Credits.
