# The shaders in Slang

`shaders/slang/*.slang` is written in Slang; the phone gets OpenGL ES 3.1, made
here on a computer and committed (`shaders/skins.*.gles`).

```sh
export QT_HOST=/opt/Qt/6.12.1/gcc_64
cmake --preset desktop -DOWL3D_SHADERS=ON
cmake --build build/desktop --target owl3d-shaders
build/desktop/tools/shaders/owl3d-shaders shaders/slang shaders
```

It needs `slangc` on the PATH (the Vulkan SDK has it). The textures and the
models are made by owl-stl's `owl-assets` (`textures/README.md`).
