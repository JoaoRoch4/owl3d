# CLAUDE.md

Owl 3D (`com.rocha.owl3d`): a demo do OpenGL ES do OwlView como app próprio (o usuário, 2026-12-25: "cria um novo repo owl3d para criar um apk só pra isso"), e o primeiro app feito com o `Owl.Style` e o `Owl.Controls` da owl-stl ("para futuros apps como terminal e ide"). O que é, como compilar e as pastas: `README.md`.

Fale português com o usuário. Código e comentários em inglês; commits em português.

## Regras

- **Lógica em C++, QML só para a tela**, fortemente tipado: nada de `var`, funções anotadas. O qmllint tem de ficar limpo (`tools/qmllint_check.py`, que a nuvem roda).
- **Janela, botão, menu ou cor genérica nova vai para a owl-stl**, não para cá. Guia: `src/external/qt/ui/README.md` de lá. Trazer uma versão nova é trocar o `OWL_COMMIT` em `cmake/owl.cmake`.
- **O desenho existe em três lugares**: aqui, no OwlView (`src/presentation/demo/`) e, em Vulkan, no Upper-Level-Vulkan (`tests/examples/confetti_cube/`). `cubeworld` e `environment` são os mesmos arquivos nos três (aqui, só o namespace muda): uma correção num deles vai aos outros. O `cubeworld` daqui tem a mais o `setSolid()`, a superfície de um modelo em vez do cubo; os materiais, o relevo e os modelos só existem aqui.
- **A luz e o relevo são da `owl::pbr`** (o usuário, 2026-12-26: "Faz mais classes no VKL para cuidar do PBR"): a malha, o material, a sombra e o alvo são as classes dela, e as contas são o módulo `pbr.slang`, que o `shaders/slang/skins.slang` importa. Uma conta de luz nova vai para lá (o Upper-Level-Vulkan), não para cá. O `cube_glass` e o `cube_ground` continuam em GLSL.
- **Textura é KTX2 em ASTC 8×8** ("Usa 8x8"), feita no computador pelo `owl-assets` da owl-stl (`-DOWL3D_TOOLS=ON`) e commitada. O que cada uma é, de quem é, e a profundidade do relevo: `textures/README.md`.
- **As imagens de origem vêm em EXR** sempre que houver (o usuário, 2026-12-26: "é para usar EXR"): `tools/assets/README.md` da owl-stl.
- **Um modelo é um arquivo `.owl3` só** (o usuário, 2026-12-26: "Tem como compilar um modelo completo para só 1 arquivo?", "Nomeia owl3"), com a malha, as três texturas e a superfície do confete: `models/README.md`. O `Model` e o `Solid` são da owl-stl, sem Qt (`owl::model`; "eu queria que ficasse dentro da STL"); o `src/model.h` daqui só leva os vetores do Qt aos de lá.
- **O app abre arquivos do usuário** (0.2.0; 2026-12-26: "já faz o app e a STL entender o que é um arquivo .blend"): o `src/scenefile.h` lê um `.owl3` (modelo ou cena), um `.blend` ou um `.zip` com um deles, fora da thread da tela, e o `ModelPainter` desenha a cena inteira. O que falta é dito na tela, nunca some calado.
  - **O caminho bom é o `.owl3`**, feito no computador (`owl-assets scene`): texturas em ASTC e a superfície do confete já calculada. Um `.blend` aberto direto leva as imagens cruas, no máximo 128 MB todas juntas.
  - O app não lê EXR: num `.zip` do Poly Haven, a normal e a aspereza ficam de fora, com aviso.
  - **Nenhum `.qml` daqui importa o `QtQuick.Dialogs`:** ele põe 14 MB no APK (quatro estilos de controles). O `src/filepicker.h` pede o arquivo ao próprio Android, e no computador cria a janela do Qt em tempo de execução.
  - O zip é o `src/ziparchive.h`, nosso: o `QZipReader` do Qt não abre zip64, e os do Poly Haven são.
- **Todo commit que muda o app sobe o patch do `VERSION`**: dele saem o `versionName` e o `versionCode`.
- Texto novo: `qsTr` em inglês e a tradução em `i18n/owl3d_pt_BR.ts`.
- **As chaves:** a de release fica no celular do usuário, nunca neste repositório nem na nuvem. O teste é outro pacote (`.debug`).

## Pegadinhas

- **Shaders:** `310 es`, porque o emulador do Android só vai até o OpenGL ES 3.1. O `#version` é a primeira linha que o driver vê: a `vkg` tira os comentários `// vkg` de antes dele, que o ANGLE recusa.
- **Sem buffer de profundidade:** `CubeWorld::order()` diz o que vem antes e depois do cubo. Um modelo precisa de um: é desenhado à parte, num `owl::pbr::Canvas`, e posto sobre o lugar (`ModelPainter`).
- **Os `skins.*.gles` são gerados:** mude o `shaders/slang/skins.slang` e rode o `owl3d-shaders` (`tools/shaders/README.md`).
- **A profundidade do relevo está em dois lugares:** o `kLooks` do `cubeview.cpp` e a textura `_arm`, cuja oclusão foi calculada para ela.
- **As formas** (o usuário, 2026-12-26: "adiciona mais formas") estão em dois lugares, com os mesmos números: a função de cada uma no `src/shape.cpp` e, para o vidro, no `shaders/shape_skin.glsl`. Uma nova é uma linha no `kKinds`, o `#elif` dela, e o nome no `.ts`. O cubo continua à parte, com os shaders dele. Só o anel não é convexo: nele o vidro anda em passos curtos.
- **Vidro sobre a cena: `backdrop: null`.** O desfoque a desenharia duas vezes por quadro.
- Os avisos "QML import could not be resolved" do empacotamento são dos módulos que já estão dentro do app, e dos exemplos das bibliotecas em `build/`.

## O APK: `./buildApk.py`

Compila, assina, instala e abre (as opções: `README.md`). **A nuvem roda este mesmo arquivo:** mudou como o APK é feito, mude nele, não no workflow. No celular, um agente chama `native python3 buildApk.py …`, ou só `./buildApk.py …` do container, que ele passa para o Termux sozinho.

- Os testes dele usam ferramentas falsas: `python3 tests/test_build_apk.py`. O pyright estrito (`pyright`) não pode dar erro.
- Nunca desinstala o app e nunca assina o release com outra chave.

## A nuvem

- **`build-apk.yml` (Build APK):** só os APKs, à mão ou pelo `./buildApk.py -g`.
- **`build.yml` (Build):** em todo push na `main` que mexe no app, em todo PR, ou à mão. Os testes num Xvfb (as imagens no artifact `shots`), os dois APKs (chamando o Build APK) e o de teste num emulador do Android 16 (`tools/emulator.sh`, artifact `emulator`). Para depurar no emulador sem compilar: `apk_run` (o APK de outra execução), `qt_log` e `starts` (abre o app várias vezes e mede).

## O MCP hello3d

Uma cena 3D que o Claude controla numa sessão na nuvem e mostra por screenshots (`.mcp.json`, código de terceiros em `vendor/`). O fluxo, e o que fazer quando as ferramentas não aparecem: `scripts/hello3d.md`.
