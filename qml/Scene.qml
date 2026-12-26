// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Material
import Owl.Controls
import Owl.Style

// The cube over the whole window, or a model in its place: a finger turns it,
// two bring it nearer or further, under falling confetti, in the light of a
// real place, by day or by night. CubeView (C++) moves and draws it; this
// passes the fingers on. The settings come over it; Back closes them, then
// leaves the app.
BackScope {
    id: root

    canGoBack: settings.shown
    onGoBack: settings.shown = false

    // What is on the screen: "Stone", and its shape if it isn't the cube.
    readonly property string seen: cube.shaped && cube.shape > 0
                                   ? qsTr("%1, %2").arg(cube.looks[cube.look]).arg(cube.shapes[cube.shape])
                                   : cube.looks[cube.look]

    // A button that opens a menu of names, one of them chosen.
    component ChoiceButton: CircleButton {
        id: button

        property list<string> names
        property int current: 0
        // What Android's bar covers at the bottom of the window.
        property real covered: 0

        signal picked(int index)

        tint: "white"
        active: menu.visible
        onClicked: menu.open()

        SmoothMenu {
            id: menu

            objectName: button.objectName + "-menu"
            y: button.height + 4
            // Longer than the window, it scrolls: down to its last name.
            bottomMargin: 8 + button.covered
            // No blur behind it: the cube would be drawn twice.
            background: GlassSurface {
                implicitWidth: 220
                draw: menu.draw
                still: menu.opened
            }

            Repeater {
                model: button.names

                MenuItem {
                    id: choice

                    required property string modelData
                    required property int index

                    objectName: button.objectName + "-" + choice.index
                    text: choice.modelData
                    checkable: true
                    checked: choice.index === button.current
                    onTriggered: button.picked(choice.index)
                }
            }
        }
    }

    CubeView {
        id: cube

        objectName: "cubeView"
        anchors.fill: parent
        Accessible.role: Accessible.Graphic
        Accessible.name: Quality.particles ? qsTr("%1, under falling confetti").arg(root.seen)
                                           : root.seen

        // Time goes by while the cube is seen.
        FrameAnimation {
            objectName: "cubeTime"
            running: cube.drawn && cube.ready && !settings.shown
                     && Application.state !== Qt.ApplicationHidden
                     && Application.state !== Qt.ApplicationSuspended
            onTriggered: cube.advance(frameTime)
        }

        // The first finger stops the cube, before it moves.
        PointHandler {
            enabled: !settings.shown
            onActiveChanged: {
                if (active) {
                    hint.opacity = 0
                    cube.grab()
                } else {
                    cube.letGo()
                }
            }
        }

        DragHandler {
            enabled: !settings.shown
            target: null
            maximumPointCount: 1
            dragThreshold: 2
            onTranslationChanged: function(delta: vector2d) { cube.turnBy(delta.x, delta.y) }
        }

        PinchHandler {
            enabled: !settings.shown
            target: null
            onScaleChanged: function(delta: real) { cube.pinchBy(delta, 0) }
            onRotationChanged: function(delta: real) { cube.pinchBy(1, delta) }
            onTranslationChanged: function(delta: vector2d) { cube.turnBy(delta.x, delta.y) }
        }

        // A mouse's own way closer.
        WheelHandler {
            enabled: !settings.shown
            onWheel: function(event: WheelEvent) {
                cube.pinchBy(Math.pow(1.1, event.angleDelta.y / 120), 0)
            }
        }
    }

    Label {
        objectName: "cubeBroken"
        anchors.centerIn: parent
        visible: !cube.drawn
        width: parent.width - 64
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: qsTr("This needs OpenGL ES 3.1")
        color: HintText.color
        font: HintText.font
    }

    // Until the first touch.
    Label {
        id: hint

        objectName: "cubeHint"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 32 + parent.SafeArea.margins.bottom
        visible: cube.drawn && !settings.shown && opacity > 0
        text: qsTr("Drag to turn, pinch to come closer")
        // Over a bright place too.
        color: "white"
        font: HintText.font
        style: Text.Raised
        styleColor: "#80121212"

        Behavior on opacity {
            NumberAnimation {
                id: hintFade

                readonly property BarAnim anim: BarAnim {}

                duration: hintFade.anim.durationFor(false)
            }
        }
    }

    Row {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.topMargin: 8 + parent.SafeArea.margins.top
        anchors.leftMargin: 8 + parent.SafeArea.margins.left
        spacing: 4
        // Not under the settings: they would show through their glass.
        visible: cube.drawn && !settings.shown

        // The other place: by day or by night.
        CircleButton {
            objectName: "cubePlace"
            source: Qt.resolvedUrl(cube.night ? "icons/sun.svg" : "icons/moon.svg")
            tint: "white"
            Accessible.name: cube.night ? qsTr("Day") : qsTr("Night")
            onClicked: cube.night = !cube.night
        }

        // What is under the confetti: the materials, and the model.
        ChoiceButton {
            objectName: "look"
            source: Qt.resolvedUrl("icons/cube.svg")
            Accessible.name: qsTr("What to look at")
            names: cube.looks
            current: cube.look
            covered: root.SafeArea.margins.bottom
            onPicked: (index) => cube.look = index
        }

        // What a material is the skin of; the model has its own shape.
        ChoiceButton {
            objectName: "shape"
            visible: cube.shaped
            source: Qt.resolvedUrl("icons/shapes.svg")
            Accessible.name: qsTr("Shape")
            names: cube.shapes
            current: cube.shape
            covered: root.SafeArea.margins.bottom
            onPicked: (index) => cube.shape = index
        }
    }

    CircleButton {
        objectName: "cubeSettings"
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 8 + parent.SafeArea.margins.top
        anchors.rightMargin: 8 + parent.SafeArea.margins.right
        visible: !settings.shown
        source: Qt.resolvedUrl("icons/settings.svg")
        tint: "white"
        Accessible.name: qsTr("Settings")
        onClicked: settings.shown = true
    }

    SettingsWindow {
        id: settings

        objectName: "settings"
        anchors.fill: parent
        driver: cube.driver
    }
}
