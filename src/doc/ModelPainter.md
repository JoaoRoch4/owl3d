# ModelPainter

## Class overview

Draws a model or a shape, in a material or of glass, and the confetti around it, with the sun's shadows, over a picture of a place. The drawing itself is `owl::pbr`'s (`Renderer`, `Mesh`, `Material`, `ShadowMap`, `Canvas`), on OpenGL ES; this class adds the app's confetti to both of its passes and lays the result over the scene.

A cube needs no depth buffer, because `CubeWorld::order()` says what goes before it. A model does, and Qt Quick keeps its own for itself, so the model is drawn apart, four samples a pixel.

## Project structure and dependencies

- Header `src/modelpainter.h`, namespace `owl3d`. Links `owl::gl` and `owl::pbr-gl`.
- `CubeView`'s render node makes one while the look is a model and drops it when it changes.
- Shaders: the model's are inside `owl::pbr`; the confetti's shadow and the final layer are `shaders/skins.*.gles`, made from `shaders/slang/skins.slang`.

## Public methods

#### static owl::gl::Result\<ModelPainter\> create(const Model& model, const Skin& skin)

Compiles the programs and uploads the mesh. `skin` is `Own` for the model's own pictures, a material's name, as `materialOf()` takes it, or the `Shape` whose glass it is. The model isn't kept.

#### bool bends() const

Whether it is of glass: `draw()` then needs the picture of the confetti behind it.

#### owl::gl::Result\<void\> draw(const World& world, const owl::gl::Buffer& block, const owl::gl::Texture& place, const owl::gl::Texture\* behind, std::uint32_t width, std::uint32_t height, const Detail& detail)

Draws one frame into a picture of its own, `width` x `height` pixels, made again when the size changes. `block` is the uniform buffer that holds `world`, for the confetti's shaders. `place` is the place's light, a level for each roughness. `behind` is the confetti behind it alone, for the glass to bend, and null for a material. `detail` comes from `Quality`: the side of the sun's picture (0: no shadows; halved until the GPU has room for it), the samples a pixel and how much of the confetti to draw. A change of any makes the pictures again.

#### owl::gl::Result\<void\> lay(const owl::gl::Buffer& block, std::uint32_t width, std::uint32_t height) const

Puts that picture over what is in the framebuffer, whose viewport is `width` x `height`. Does nothing before the first `draw()`.

#### static Mat4 sunFromWorld(QVector3D to_sun)

The matrix of what the sun sees, for `World::sun_from_world`.

## Ownership and lifecycle

A movable value that owns its GPU objects. Destroy it with the context that made it current: `CubeNode::releaseResources()` does.

## Thread safety

The render thread only, with Qt's context current. Each call leaves Qt's framebuffer bound; blending, depth and viewport are left changed, which `CubeNode::changedStates()` tells Qt.
