# CubeView

## Class overview

The QML item that shows the scene: a cube or a model under falling confetti, in the light of a real place. `CubeWorld` moves it, `CubeView` draws it among the scene graph's own commands, and `Scene.qml` passes the fingers and the time on.

## Project structure and dependencies

- Header `src/cubeview.h`, namespace `owl3d`, QML module `Owl3d`.
- Needs Qt Quick with the OpenGL backend (OpenGL ES 3.1 or newer), `owl::gl` and `owl::pbr-gl`.

## Class hierarchy

`CubeView` → `QQuickItem` → `QObject`. `QQuickItem` gives it a place in the scene and `updatePaintNode()`, where it hands over a `QSGRenderNode`.

## Properties

| Property | Type | READ | WRITE | NOTIFY | Description |
|---|---|---|---|---|---|
| `drawn` | `bool` | `drawn` | | `drawnChanged` | False where OpenGL ES can't draw it: a window of another API, or a driver that refused the shaders. Read-only. |
| `ready` | `bool` | `ready` | | `readyChanged` | The place and the model were read. Nothing is drawn before. Read-only. |
| `night` | `bool` | `night` | `setNight` | `nightChanged` | Which place lights the scene. At first, the one the hour asks for. |
| `looks` | `QStringList` | `looks` | | | What can be looked at, by its translated name: the glass cube, the compressor, the materials. Constant. |
| `look` | `int` | `look` | `setLook` | `lookChanged` | Which of `looks` is shown, 0 (glass) at first. A number that isn't in the list changes nothing. |
| `shapes` | `QStringList` | `shapes` | | | The shapes, by their translated names. Constant. |
| `shape` | `int` | `shape` | `setShape` | `shapeChanged` | Which of `shapes`, 0 (the cube) at first. It is made on a pool thread; the one before stays until it is ready. |
| `shaped` | `bool` | `shaped` | | `lookChanged` | Whether what is looked at has the shape: the compressor has its own. Read-only. |
| `driver` | `QString` | `driver` | | `driverChanged` | The GPU and its OpenGL ES version, once it drew. Read-only. |

## Invokable methods

#### void advance(qreal seconds)

Moves the world by that time and asks for a new frame. Nothing moves by itself.

#### void grab()

#### void letGo()

The first finger down, and the last one up: the scene keeps the turn it had when let go.

#### void turnBy(qreal x, qreal y)

One finger moved by that many dp.

#### void pinchBy(qreal scale, qreal degrees)

Two fingers: `scale` times as far apart, turned by `degrees`.

## Public methods

#### static bool darkAt(int hour)

Whether it is dark at that hour of the day: before 6 and from 18 on.

#### const CubeWorld& world() const

The world it draws, for tests.

## Protected overrides

| Method | From | What it does |
|---|---|---|
| `updatePaintNode` | `QQuickItem` | Hands the frame to the render node, with the GUI thread waiting |
| `itemChange` | `QQuickItem` | Finds out which graphics API a new window draws with |
| `geometryChange` | `QQuickItem` | Tells the world the view's size |

## Ownership and lifecycle

Owned by its QML parent. The render node shares the model and the place through `std::shared_ptr`. The thread pool is the last member, so the item waits for what is being read before anything it uses goes.

## Thread safety

The GUI thread. Files are read on a pool thread and drawn on the render thread; both only reach the item through queued calls.

## QML exposure

`CubeView` in `import Owl3d`. Never put it in an item with `layer.enabled`: it would come out upside down there. Glass over it takes `backdrop: null`, or the scene is drawn twice a frame.
