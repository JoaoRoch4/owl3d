// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Owl.Controls
import Owl.Style

// The settings over the cube, in Owl.Controls' own window of tabs: the looks,
// what draws the cube, and who made what is on the screen. No blur behind it:
// the cube would be drawn twice.
TabWindow {
    id: root

    property bool shown: false
    // The GPU and its OpenGL ES (CubeView).
    required property string driver

    tabs: AppTabs { id: sections }
    title: qsTr("Settings")
    visible: opacity > 0
    enabled: root.shown
    opacity: root.shown ? 1 : 0
    onBackTapped: root.shown = false

    Behavior on opacity {
        NumberAnimation {
            id: fade

            readonly property WindowSlideAnim anim: WindowSlideAnim {}

            duration: fade.anim.durationFor(root.shown)
        }
    }

    AppInfo {
        id: about

        driver: root.driver
    }

    Toast {
        id: toast

        parent: root
        objectName: "settingsToast"
    }

    AppearanceSettings {
        width: parent.width
        visible: sections.current === "appearance"
        offersBlur: false
        offersScrollBar: false
    }

    // How the scene is drawn (the user, 2026-12-26).
    ColumnLayout {
        width: parent.width
        visible: sections.current === "graphics"
        spacing: 2

        SettingsToggle {
            objectName: "particlesToggle"
            Layout.fillWidth: true
            label: qsTr("Particles")
            subtitle: qsTr("The falling confetti and its shadows.")
            on: Quality.particles
            onFlipped: Quality.particles = !Quality.particles
        }

        SettingsCombo {
            objectName: "resolution"
            Layout.fillWidth: true
            label: qsTr("Resolution")
            subtitle: qsTr("Fewer pixels are drawn faster. Automatic uses all it can without lagging.")
            options: Quality.resolutionNames
            current: Quality.resolution
            // The window itself: under it is the cube, which would be drawn twice.
            backdrop: root
            onPicked: (index) => Quality.resolution = index
        }

        SettingsCombo {
            objectName: "shadow"
            Layout.fillWidth: true
            label: qsTr("Shadow resolution")
            subtitle: qsTr("How sharp they are. The cube's always are; Off takes those away too.")
            options: Quality.shadowNames
            current: Quality.shadow
            backdrop: root
            onPicked: (index) => Quality.shadow = index
        }

        SettingsCombo {
            objectName: "occlusion"
            Layout.fillWidth: true
            label: qsTr("Ambient occlusion resolution")
            subtitle: qsTr("The shade in the cracks and the corners.")
            options: Quality.occlusionNames
            current: Quality.occlusion
            backdrop: root
            onPicked: (index) => Quality.occlusion = index
        }

        SettingsCombo {
            objectName: "smoothing"
            Layout.fillWidth: true
            label: qsTr("Anti-aliasing")
            subtitle: qsTr("How smooth the edges are. The cube's always are.")
            options: Quality.smoothingNames
            current: Quality.smoothing
            backdrop: root
            onPicked: (index) => Quality.smoothing = index
        }
    }

    InfoSections {
        width: parent.width
        visible: sections.current === "graphics"
        sections: about.sections
        sidePadding: 4
        onTapped: (row) => {
            Clipboard.setText(row.value)
            toast.show(qsTr("Copied: %1").arg(row.label))
        }
        onHeld: (row) => {
            Clipboard.setText(row.value)
            toast.show(qsTr("Copied: %1").arg(row.label))
        }
    }

    CreditsPage {
        width: parent.width
        visible: sections.current === "credits"
    }
}
