// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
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
