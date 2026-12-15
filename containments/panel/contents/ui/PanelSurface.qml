import QtQuick
import QtQuick.Window

Item {
    id: root
    implicitWidth: 1366
    implicitHeight: 24
    // The generated physical strip combines gradient and frame into one texture,
    // avoiding separate Rectangle geometry snapping in the software scene graph.
    readonly property int physicalHeight: Math.max(1, Math.min(192, Math.round(height * root.Screen.devicePixelRatio)))
    Image {
        anchors.fill: parent
        source: "generated/panel-" + root.physicalHeight + ".png"
        fillMode: Image.Stretch
        smooth: false
        mipmap: false
        asynchronous: false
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
