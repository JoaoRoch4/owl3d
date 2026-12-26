# Owl 3D

Um cubo, uma esfera, um anel e outras formas, de vidro, de pedra ou de tijolo, ou um modelo (um compressor de ar, um baú, uma lanterna, um ukulele, uma filmadora, um barril), sob uma chuva de confete, na luz de um lugar de verdade, desenhado com OpenGL ES dentro do Qt Quick. É a demo escondida do [OwlView](https://github.com/JoaoRoch4/OwlView) num app só dela, `com.rocha.owl3d`, para Android 9 ou mais novo (arm64).

- **Um dedo** gira o cubo, e soltar no meio do gesto o deixa rodando.
- **Dois dedos** aproximam e afastam.
- **Os botões** trocam o lugar (dia ou noite), o que se olha (o vidro, um de dez materiais ou um de seis modelos) e a forma que veste o vidro ou o material: cubo, esfera, cilindro, cápsula, anel, pirâmide ou octaedro.
- **A pasta** abre um arquivo seu: um `.owl3`, um `.blend` ou um `.zip` com um deles, como os do Poly Haven. O app diz o que não deu para mostrar. Num computador, também `owl3d <arquivo>`.
- **Configurações:** o tema, as cores e o vidro; em Gráficos, as partículas, a resolução da sombra e da oclusão ambiente e o anti-aliasing; as informações do sistema e os créditos.

## Instalar

No celular, a partir do Termux ou do container Fedora:

```sh
./buildApk.py        # compila aqui, assina, instala e abre
./buildApk.py -g     # o mesmo, mas quem compila é a nuvem
```

| Opção | O que faz |
|---|---|
| `-D` | O app de teste, `com.rocha.owl3d.debug`, ao lado do outro |
| `-x` | O app na velocidade máxima (ThinLTO e `-O3`, ajustado para o Cortex-A73): demora mais para compilar |
| `-g` | Usa o APK que a nuvem fez deste commit, ou pede um e espera |
| `-n` | Só o APK, em `apk/`, sem instalar |
| `-c` | Recomeça a pasta de build |
| `-C` | Confere o QML antes (qmllint) |
| `-j N` | Quantos compiladores ao mesmo tempo (3 no celular) |
| `-l` | Mostra o que a máquina tem e o que falta |

As letras se juntam: `./buildApk.py -xg` é o mais rápido, feito pela nuvem. Ele assina com `~/.android/release.keystore` (a senha em `release.pass`, ao lado); sem essa chave, o APK sai como `-unsigned`. Nunca desinstala nada: se o app instalado tem outra chave, ele avisa e para. O log de cada execução fica em `logs/`.

**Só pelo GitHub:** [Actions → Build APK](https://github.com/JoaoRoch4/owl3d/actions/workflows/build-apk.yml) → *Run workflow*. O APK sai em *Artifacts*:

| Artifact | O que é |
|---|---|
| `owl3d-android-test` | Assinado com a chave de debug do runner: instala direto. Essa chave muda a cada execução, então o `-Dg` assina de novo com a sua. |
| `owl3d-android` | Sem assinatura: a chave de release não sai do seu celular. |
| `owl3d-android-max`, `owl3d-android-test-max` | Os mesmos dois na velocidade máxima, só quando pedidos (`release-max`, `debug-max`). |

## Compilar

Precisa do CMake 3.28, do Ninja, do clang 23 (ou GCC 14) e do Qt 6.12.1. As bibliotecas próprias ([owl-stl](https://github.com/JoaoRoch4/owl-stl) e a `vkg` do [Upper-Level-Vulkan](https://github.com/JoaoRoch4/Upper-Level-Vulkan)) vêm do GitHub no configure, no commit de `cmake/owl.cmake`.

```sh
# No computador, com os testes
export QT_HOST=/opt/Qt/6.12.1/gcc_64
cmake --preset desktop && cmake --build --preset desktop && ctest --preset desktop

# O APK de teste, sem instalar
./buildApk.py -Dn
```

O `buildApk.py` acha o Qt em `~/Qt` ou `/opt/Qt` e o SDK em `~/android-sdk`, `~/Android/Sdk` ou `/opt/android-sdk`; em outro lugar, `$QT_HOST`, `$QT_ANDROID`, `$ANDROID_HOME` e `$ANDROID_NDK_HOME` dizem onde.

O `.github/qt-download.py` baixa o Qt sem conta: `.github/qt-download.py 6.12.1 /opt/Qt desktop --addons qtshadertools` (e `android`).

## Como é feito

| Pasta | O que tem |
|---|---|
| `src/cubeworld` | O movimento: o giro, a inércia, o confete. Sem OpenGL, testável sozinho. |
| `src/environment` | Lê um `.hdr` e tira dele o sol, a luz ambiente e os reflexos borrados. |
| `src/cubeview` | O item do Qt Quick: um `QSGRenderNode` que desenha tudo pelo `owl::gl`. |
| `src/modelpainter` | O modelo, com as sombras: as classes da `owl::pbr` (que desenham também em Vulkan e em OpenGL) e o confete no meio. |
| `src/quality` | O que se escolhe em Configurações → Gráficos; o `src/keptlooks` guarda. |
| `src/shape` | As formas além do cubo, cada uma por uma função: a malha, as texturas nela e onde o confete pousa. |
| `src/model.h` | Os nomes daqui para o `Model` e o `Solid` da owl-stl: o arquivo do modelo, e a superfície onde o confete pousa. |
| `src/doc/` | A referência das classes do modelo. |
| `shaders/` | O GLSL ES 3.10. O vidro segue o raio de cada pixel por até 3 paredes da forma; os materiais têm relevo de verdade, com sombra. Os `skins.*` saem de `shaders/slang/`. |
| `qml/` | A tela, as configurações e os créditos, com as janelas e os controles do `Owl.Controls`. |
| `textures/`, `models/` | Os lugares, os dez materiais e os seis modelos. As texturas são KTX2 em ASTC 8×8. |
| `tools/shaders/` | O programa que faz os shaders do Slang (só no computador). As texturas e os modelos são feitos pelo `owl-assets` da owl-stl. |
| `tests/` | Os testes, o da tela inclusive. |

## Créditos

- HDRIs **Simons Town Rocks** e **Golden Bay**, de [Greg Zaal](https://gregzaal.com/), seis modelos ([quais, e de quem](models/README.md)) e dez materiais ([idem](textures/README.md)), do [Poly Haven](https://polyhaven.com) (CC0).
- Ícones [Phosphor Duotone](https://github.com/phosphor-icons/core) (MIT). Icons from [SVG Repo](https://www.svgrepo.com).
- [Qt 6](https://www.qt.io) (LGPL 3) e [libktx](https://github.com/KhronosGroup/KTX-Software) (Apache 2.0).
- Feito com a ajuda de IA.

O código é BSD-3-Clause (`LICENSE`).
