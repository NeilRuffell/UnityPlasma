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
    // Unity title uses the configured window-title font, at 96 logical DPI.
    // Ubuntu Bold 11 is the matched typography trial; original settings pending.
    property string titleText: "Ubuntu Desktop"
    property bool titleActive: true
    Repeater {
        model: [{dx:1,dy:0},{dx:-1,dy:0},{dx:0,dy:1},{dx:0,dy:-1}]
        Text {
            required property var modelData
            x: titleLabel.x + modelData.dx
            y: titleLabel.y + modelData.dy
            text: titleLabel.text
            font: titleLabel.font
            renderType: Text.NativeRendering
            color: "#333333"
        }
    }
    Text {
        id: titleLabel
        objectName: "titleLabel"
        anchors.left: parent.left
        anchors.leftMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        text: root.titleText
        font.family: "Ubuntu"
        font.pointSize: 11
        font.bold: true
        renderType: Text.NativeRendering
        color: root.titleActive ? "#dfdbd2" : "#807d78"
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
