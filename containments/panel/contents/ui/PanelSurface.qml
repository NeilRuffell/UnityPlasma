import QtQuick

Item {
    id: root
    implicitWidth: 1366
    implicitHeight: 24
    // Provisional fixture values until historical sources are measured.
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: "#4c4844" }
            GradientStop { position: 1; color: "#302e2b" }
        }
    }
    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: "#23211f"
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
        color: "#dfdbd6"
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
                color: "#dfdbd6"
                font.family: "Ubuntu"
                font.pixelSize: 13
            }
        }
    }
}
