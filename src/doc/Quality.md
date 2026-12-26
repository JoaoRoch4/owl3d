# Quality

## Class overview

How the scene is drawn, as Settings, Graphics lets the user choose: whether the confetti falls, and how fine the shadows, the ambient occlusion and the edges are. `CubeView` redraws when it changes. It keeps nothing on disk; `KeptLooks` saves it and brings it back.

## Project structure and dependencies

- Header `src/quality.h`, namespace `owl3d`, QML module `Owl3d`. Needs Qt Core and Qt Qml.
- `SettingsWindow.qml` shows it; `CubeView` reads it; `KeptLooks` keeps it.

## Properties

Each combo has the names of its choices and the number of the chosen one. A number that names no choice changes nothing. All share one signal, `changed()`.

| Property | Type | READ | WRITE | Description |
|---|---|---|---|---|
| `particles` | `bool` | `particles` | `setParticles` | The confetti and its shadows |
| `shadowNames` | `QStringList` | `shadowNames` | | Off, 512, 1024, 2048, 4096. Constant. |
| `shadow` | `int` | `shadow` | `setShadow` | Which of them: the side, in texels, of the picture the sun sees. At first 1024. |
| `occlusionNames` | `QStringList` | `occlusionNames` | | Off, 64, 128, 512, 2048. Constant. |
| `occlusion` | `int` | `occlusion` | `setOcclusion` | Which of them: how fine the shade in the cracks may be. At first 2048, all the textures have. |
| `smoothingNames` | `QStringList` | `smoothingNames` | | Off, MSAA 2×, 4× and 8×, up to what the GPU has |
| `smoothing` | `int` | `smoothing` | `setSmoothing` | Which of them. At first 4×. |

## Public methods

#### static Quality\* instance()

The one of the whole app, also the QML singleton.

#### std::uint32_t shadowSide() const, occlusionSide() const, samples() const

What the choices stand for: texels a side, 0 for off; samples a pixel, 1 for no anti-aliasing. These are the values kept on the disk, so another list of choices doesn't change what an old file means. `setShadowSide`, `setOcclusionSide` and `setSamples` choose by them.

#### void setMostSamples(std::uint32_t most)

Told by `CubeView` once the GPU is known. A choice above it shows as the most there is, and `samples()` still says what was chosen: `ModelPainter` draws with what the GPU has.

## What each one costs

- The shadows' picture is drawn again each frame and takes 8 bytes a texel: 4096 is 128 MB. It is the compressor's and the shapes'; the cube has its own way of casting shadows, which Off takes away too.
- The occlusion is baked in the textures: a coarse one looks softer and is no faster.
- The samples are the compressor's and the shapes'. The cube's edges are smoothed by its shaders.

## Ownership and lifecycle

A static object, never deleted by QML.

## Thread safety

The GUI thread. `CubeView` copies what it needs into the frame it hands to the render thread.
