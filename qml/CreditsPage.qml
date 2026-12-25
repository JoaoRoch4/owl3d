// SPDX-License-Identifier: BSD-3-Clause

pragma ComponentBehavior: Bound

import QtQuick
import Owl.Controls
import Owl.Style

// Who made what is on the screen.
Column {
    id: root

    spacing: 6
    topPadding: 4

    component Line: DrawnText {
        width: root.width
        look: BodyText
        textFormat: Text.StyledText
        wrapMode: Text.Wrap
    }
    component Heading: SectionLabel {
        topPadding: 12
    }

    Line {
        text: qsTr("Owl 3D: a cube drawn with OpenGL ES, in Qt Quick.") + "<br>"
              + LinkText.inLink("https://github.com/JoaoRoch4/owl3d", "github.com/JoaoRoch4/owl3d")
    }

    Heading { text: qsTr("The light") }
    Line {
        text: qsTr("The HDRIs %1 and %2, by %3.")
              .arg(LinkText.inLink("https://polyhaven.com/a/simons_town_rocks", "Simons Town Rocks"))
              .arg(LinkText.inLink("https://polyhaven.com/a/golden_bay", "Golden Bay"))
              .arg(LinkText.inLink("https://gregzaal.com/", "Greg Zaal"))
    }

    Heading { text: qsTr("The stone") }
    Line {
        text: qsTr("%1, by Amal Kumar.")
              .arg(LinkText.inLink("https://polyhaven.com/a/dark_rock_02", "Dark Rock 02"))
    }
    Line {
        text: qsTr("The light and the stone come from %1, in the public domain (CC0).")
              .arg(LinkText.inLink("https://polyhaven.com/license", "Poly Haven"))
    }

    Heading { text: qsTr("The icons") }
    Line {
        text: qsTr("%1, MIT. Icons from %2.")
              .arg(LinkText.inLink("https://github.com/phosphor-icons/core", "Phosphor Duotone"))
              .arg(LinkText.inLink("https://www.svgrepo.com", "SVG Repo"))
    }

    Heading { text: qsTr("The app") }
    Line {
        text: qsTr("%1, LGPL 3; the windows and the controls, %2; OpenGL ES through %3.")
              .arg(LinkText.inLink("https://www.qt.io", "Qt 6"))
              .arg(LinkText.inLink("https://github.com/JoaoRoch4/owl-stl", "owl-stl"))
              .arg(LinkText.inLink("https://github.com/JoaoRoch4/Upper-Level-Vulkan", "vkl"))
    }
    Line {
        text: qsTr("OpenGL ES is a trademark of Khronos and Android is one of Google. Neither has a part in this app.")
    }
    Line {
        text: qsTr("Made with the help of AI.")
    }
}
