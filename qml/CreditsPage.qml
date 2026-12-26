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
    // One of Poly Haven's: its page there is its id.
    function ofPolyHaven(id: string, name: string): string {
        return LinkText.inLink("https://polyhaven.com/a/" + id, name)
    }

    Line {
        text: qsTr("Owl 3D: shapes and models drawn with OpenGL ES, in Qt Quick.") + "<br>"
              + LinkText.inLink("https://github.com/JoaoRoch4/owl3d", "github.com/JoaoRoch4/owl3d")
    }

    Heading { text: qsTr("The light") }
    Line {
        text: qsTr("The HDRIs %1 and %2, by %3.")
              .arg(root.ofPolyHaven("simons_town_rocks", "Simons Town Rocks"))
              .arg(root.ofPolyHaven("golden_bay", "Golden Bay"))
              .arg(LinkText.inLink("https://gregzaal.com/", "Greg Zaal"))
    }

    Heading { text: qsTr("The models") }
    Line {
        text: qsTr("%1, by %2.")
              .arg(root.ofPolyHaven("old_military_compressor", "Old Military Compressor"))
              .arg("Brian Speight")
    }
    Line {
        text: qsTr("%1, by %2.")
              .arg(root.ofPolyHaven("treasure_chest", "Treasure Chest"))
              .arg("Rico Cilliers")
    }
    Line {
        text: qsTr("%1, by %2.")
              .arg(root.ofPolyHaven("Lantern_01", "Lantern 01"))
              .arg("Rajil Jose Macatangay")
    }
    Line {
        text: qsTr("%1, by %2.")
              .arg(root.ofPolyHaven("Ukulele_01", "Ukulele 01"))
              .arg("Joseph Burgan")
    }
    Line {
        text: qsTr("%1, by %2 and %3.")
              .arg(root.ofPolyHaven("vintage_video_camera", "Vintage Video Camera"))
              .arg("James Ray Cock").arg("Jenelle van Heerden")
    }
    Line {
        text: qsTr("%1, by %2.")
              .arg(root.ofPolyHaven("Barrel_01", "Barrel 01"))
              .arg("Jorge Camacho")
    }

    Heading { text: qsTr("The materials") }
    Line {
        text: qsTr("%1, %2, %3 and %4, by %5.")
              .arg(root.ofPolyHaven("dark_rock_02", "Dark Rock 02"))
              .arg(root.ofPolyHaven("patterned_terracotta_tiling", "Patterned Terracotta Tiling"))
              .arg(root.ofPolyHaven("broken_brick_wall", "Broken Brick Wall"))
              .arg(root.ofPolyHaven("checkered_pavement_tiles", "Checkered Pavement Tiles"))
              .arg("Amal Kumar")
    }
    Line {
        text: qsTr("%1, %2 and %3, by %4.")
              .arg(root.ofPolyHaven("herringbone_concrete_tile_03", "Herringbone Concrete Tile 03"))
              .arg(root.ofPolyHaven("brick_pavement_04", "Brick Pavement 04"))
              .arg(root.ofPolyHaven("whitewashed_brick", "Whitewashed Brick"))
              .arg("Charlotte Baglioni")
    }
    Line {
        text: qsTr("%1, by %2.")
              .arg(root.ofPolyHaven("floor_tiles_08", "Floor Tiles 08"))
              .arg("Rob Tuytel")
    }
    Line {
        text: qsTr("%1, by %2.")
              .arg(root.ofPolyHaven("wooden_barrel", "Wooden Barrel"))
              .arg("Dimitrios Savva")
    }
    Line {
        text: qsTr("%1, by %2.")
              .arg(root.ofPolyHaven("marble_cliff_03", "Marble Cliff 03"))
              .arg("Amal Kumar")
    }
    Line {
        text: qsTr("The light, the models and the materials come from %1, in the public domain (CC0).")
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
        text: qsTr("%1, LGPL 3; the windows and the controls, %2; OpenGL ES through %3; the textures' files, %4, Apache 2.0.")
              .arg(LinkText.inLink("https://www.qt.io", "Qt 6"))
              .arg(LinkText.inLink("https://github.com/JoaoRoch4/owl-stl", "owl-stl"))
              .arg(LinkText.inLink("https://github.com/JoaoRoch4/Upper-Level-Vulkan", "vkl"))
              .arg(LinkText.inLink("https://github.com/KhronosGroup/KTX-Software", "libktx"))
    }
    Line {
        text: qsTr("OpenGL ES is a trademark of Khronos and Android is one of Google. Neither has a part in this app.")
    }
    Line {
        text: qsTr("Made with the help of AI.")
    }
}
