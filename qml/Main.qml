// SPDX-License-Identifier: BSD-3-Clause

import QtQuick
import Owl.Controls

// The window: the whole screen on the phone, a phone's shape on a desktop.
AppWindow {
    width: 360
    height: 802
    visibility: Qt.platform.os === "android" ? Window.FullScreen : Window.Windowed
    // Under the system's bars too: the scene keeps its buttons out of them.
    flags: Qt.Window | Qt.ExpandedClientAreaHint | Qt.NoTitleBarBackgroundHint
    title: "Owl 3D"

    Scene {
        anchors.fill: parent
        focus: true
    }
}
