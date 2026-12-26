# The model's classes

Reference for the C++ that reads, holds and draws a model in Owl 3D.

| Page | What it documents |
|---|---|
| [shape.md](shape.md) | The shapes a material or the glass can have |
| [ModelPainter.md](ModelPainter.md) | `ModelPainter`, which draws a model and its shadows |
| [drawparts.md](drawparts.md) | What the drawings share: the `World` block, shaders and materials |
| [Quality.md](Quality.md) | `Quality`, what the user chooses of how it is drawn |
| [CubeView.md](CubeView.md) | `CubeView`, the QML item that shows it all |

`Model`, a `.owl3` file, and `Solid`, the surface the confetti lands on, are owl-stl's: `owl/model/model.h` and `solid.h`.
