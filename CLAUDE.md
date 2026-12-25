# CLAUDE.md

Owl 3D (`com.rocha.owl3d`): a demo do OpenGL ES do OwlView como app próprio (o usuário, 2026-12-25: "cria um novo repo owl3d para criar um apk só pra isso"), e o primeiro app feito com o `Owl.Style` e o `Owl.Controls` da owl-stl ("para futuros apps como terminal e ide"). O que é, como compilar e as pastas: `README.md`.

Fale português com o usuário. Código e comentários em inglês; commits em português.

## Regras

- **Lógica em C++, QML só para a tela**, fortemente tipado: nada de `var`, funções anotadas. O qmllint tem de ficar limpo (`tools/qmllint_check.py`, que a nuvem roda).
- **Janela, botão, menu ou cor genérica nova vai para a owl-stl**, não para cá. Guia: `src/external/qt/ui/README.md` de lá. Trazer uma versão nova é trocar o `OWL_COMMIT` em `cmake/owl.cmake`.
- **O desenho existe em três lugares**: aqui, no OwlView (`src/presentation/demo/`) e, em Vulkan, no Upper-Level-Vulkan (`tests/examples/confetti_cube/`). `cubeworld` e `environment` são os mesmos arquivos nos três (aqui, só o namespace muda): uma correção num deles vai aos outros.
- **Todo commit que muda o app sobe o patch do `VERSION`**: dele saem o `versionName` e o `versionCode`.
- Texto novo: `qsTr` em inglês e a tradução em `i18n/owl3d_pt_BR.ts`.
- **As chaves:** a de release fica no celular do usuário, nunca neste repositório nem na nuvem. O teste é outro pacote (`.debug`).

## Pegadinhas

- **Shaders:** `310 es`, porque o emulador do Android só vai até o OpenGL ES 3.1. O `#version` é a primeira linha que o driver vê: a `vkg` tira os comentários `// vkg` de antes dele, que o ANGLE recusa.
- **Sem buffer de profundidade:** `CubeWorld::order()` diz o que vem antes e depois do cubo.
- **Vidro sobre a cena: `backdrop: null`.** O desfoque a desenharia duas vezes por quadro.
- Os avisos "QML import could not be resolved" do empacotamento são dos módulos que já estão dentro do app, e dos exemplos das bibliotecas em `build/`.

## A nuvem (`.github/workflows/build.yml`)

Em todo push na `main` que mexe no app, em todo PR, ou à mão: os testes num Xvfb (as imagens no artifact `shots`), os dois APKs, e o de teste num emulador do Android 16 (`tools/emulator.sh`, artifact `emulator`).

## O MCP hello3d

Uma cena 3D que o Claude controla numa sessão na nuvem e mostra por screenshots (`.mcp.json`, código de terceiros em `vendor/`). O fluxo, e o que fazer quando as ferramentas não aparecem: `scripts/hello3d.md`.
