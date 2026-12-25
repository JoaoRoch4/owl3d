# Owl 3D

Um cubo de vidro ou de pedra sob uma chuva de confete, na luz de um lugar de verdade, desenhado com OpenGL ES dentro do Qt Quick. É a demo escondida do [OwlView](https://github.com/JoaoRoch4/OwlView) num app só dela, `com.rocha.owl3d`, para Android 9 ou mais novo (arm64).

- **Um dedo** gira o cubo, e soltar no meio do gesto o deixa rodando.
- **Dois dedos** aproximam e afastam.
- **Os botões** trocam o lugar (dia ou noite) e o material (vidro ou pedra).
- **Configurações:** o tema, as cores, o vidro, as informações do sistema e os créditos.

## Instalar

Os APKs saem do workflow **Build** ([Actions](https://github.com/JoaoRoch4/owl3d/actions/workflows/build.yml)), em *Artifacts*:

| Artifact | O que é |
|---|---|
| `owl3d-android-test` | Assinado com a chave de debug do runner: instala direto, como `com.rocha.owl3d.debug`. Essa chave muda a cada execução, então desinstale o teste anterior antes de instalar outro. |
| `owl3d-android` | Sem assinatura. No Termux, `tools/install.sh` baixa o mais novo, assina com a chave de release e instala. |

## Compilar

Precisa do CMake 3.28, do Ninja, do clang 23 (ou GCC 14) e do Qt 6.12.1. As bibliotecas próprias ([owl-stl](https://github.com/JoaoRoch4/owl-stl) e a `vkg` do [Upper-Level-Vulkan](https://github.com/JoaoRoch4/Upper-Level-Vulkan)) vêm do GitHub no configure, no commit de `cmake/owl.cmake`.

```sh
# No computador, com os testes
export QT_HOST=/opt/Qt/6.12.1/gcc_64
cmake --preset desktop && cmake --build --preset desktop && ctest --preset desktop

# O APK (android: sem assinatura; android-test: com a chave de debug)
export QT_ANDROID=/opt/Qt/6.12.1/android_arm64_v8a ANDROID_HOME=… ANDROID_NDK_HOME=…
cmake --preset android-test && cmake --build --preset android-test
```

O `.github/qt-download.py` baixa o Qt sem conta: `.github/qt-download.py 6.12.1 /opt/Qt desktop --addons qtshadertools` (e `android`).

## Como é feito

| Pasta | O que tem |
|---|---|
| `src/cubeworld` | O movimento: o giro, a inércia, o confete. Sem OpenGL, testável sozinho. |
| `src/environment` | Lê um `.hdr` e tira dele o sol, a luz ambiente e os reflexos borrados. |
| `src/cubeview` | O item do Qt Quick: um `QSGRenderNode` que desenha tudo pelo `owl::gl`. |
| `shaders/` | O GLSL ES 3.10. O vidro segue o raio de cada pixel por até 3 paredes do cubo. |
| `qml/` | A tela, as configurações e os créditos, com as janelas e os controles do `Owl.Controls`. |
| `textures/` | Os lugares e a pedra. |
| `tests/` | Os testes, o da tela inclusive. |

## Créditos

- HDRIs **Simons Town Rocks** e **Golden Bay**, de [Greg Zaal](https://gregzaal.com/), e a pedra **Dark Rock 02**, de Amal Kumar, do [Poly Haven](https://polyhaven.com) (CC0).
- Ícones [Phosphor Duotone](https://github.com/phosphor-icons/core) (MIT). Icons from [SVG Repo](https://www.svgrepo.com).
- [Qt 6](https://www.qt.io) (LGPL 3).
- Feito com a ajuda de IA.

O código é BSD-3-Clause (`LICENSE`).
