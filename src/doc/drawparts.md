# drawparts.h

## Overview

What the cube's drawing (`cubeview.cpp`) and the model's (`modelpainter.cpp`) share: the uniform block every shader reads, and shaders and textures out of the app's resources. Namespace `owl3d`.

## Types

| Name | Kind | Description |
|---|---|---|
| `Pipeline` | alias | `owl::gl::pipeline<owl::gl::kind::graphics>` |
| `Material` | alias | `owl::pbr::Material<kApi>`: color, normals, and occlusion with roughness and metalness or height |
| `Mat4`, `Vec4` | alias | `owl::pbr`'s: 16 floats by columns, and 4 floats |
| `World` | struct | The block `World` of `cube_world.glsl` and `skins.slang`, by std140 |
| `World::Piece` | struct | A piece of confetti: place and size, turn (a quaternion), color and shape |
| `Draw` | struct | `cube_piece.vert.gles`'s push constants: the first piece, and whether they go into a picture of their own |

## Constants

| Name | Value | Description |
|---|---|---|
| `kApi` | `owl::pbr::Api::opengles` | What Qt Quick draws with |
| `kQuadVertices` | 6 | Two triangles |

## Functions

#### Vec4 vec4(QVector3D xyz, float w)

#### Mat4 mat4(const QMatrix4x4& from)

Qt's types as the shaders'.

#### QByteArray bytesOf(const QString& path)

A resource's bytes; empty if there is none.

#### owl::gl::Result\<Pipeline\> pipelineOf(const QString& vertex, const QString& fragment, const owl::gl::DrawState& state, const std::string& name)

The program of two files of `:/shaders/`, with `cube_world.glsl` put in the place of its `#include` line. `name` appears in its errors.

#### owl::gl::Result\<Material\> materialOf(const QString& name)

Uploads `name_color.ktx2`, `name_normal.ktx2` and `name_arm.ktx2` of `:/demo/`. The other overload takes an `owl::model::Pictures`. A GPU without ASTC gets them as RGBA8, 16 times as large.

#### owl::gl::Error glError(owl::pbr::Error error)

#### owl::pbr::Error pbrError(const owl::gl::Error& error)

One library's error as the other's.

The functions that make GPU objects run on the render thread, with Qt's context current.
