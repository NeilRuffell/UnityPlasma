import QtQuick
import QtQuick.Window

Item {
    id: root
    implicitWidth: 1366
    implicitHeight: 24
    // Xenial Ambiance apps/unity.css: shade(dark_bg_color, 1.5 / 1.04).
    // RGB endpoints derived by GTK HSL shade; physical one-row frame is a fractional-DPR adaptation.
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.rgba(91.875/255, 89.625/255, 80.625/255, 1) }
            GradientStop { position: 1; color: Qt.rgba(62.504/255, 61.422/255, 57.096/255, 1) }
        }
    }
    Rectangle {
        anchors.top: parent.top
        width: parent.width
        height: 1 / Math.max(1, root.Screen.devicePixelRatio)
        color: "#626055"
    }
    Text {
        anchors.left: parent.left
        // Unity 7 PanelMenuView: MAIN_LEFT_PADDING + TITLE_PADDING.
        anchors.leftMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        text: "Ubuntu Desktop"
        font.family: "Ubuntu"
        font.pixelSize: 13
        font.bold: true
        color: "#dfdbd2"
    }
    Row {
        anchors.right: parent.right
        anchors.rightMargin: 9
        anchors.verticalCenter: parent.verticalCenter
        spacing: 12
        Repeater {
            model: ["◉", "▰", "◖))", "12:34", "⏻"]
            Text {
                required property string modelData
                text: modelData
                color: "#dfdbd2"
                font.family: "Ubuntu"
                font.pixelSize: 13
            }
        }
    }
}
