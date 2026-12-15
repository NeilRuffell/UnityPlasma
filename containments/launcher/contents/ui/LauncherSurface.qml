import QtQuick
import org.kde.kirigami as Kirigami
import "generated/assets.js" as Art

Item {
    id: root
    implicitWidth: 64
    implicitHeight: 744
    // Width verified from UnitySettings.cpp. Other geometry and colors
    // are an explicit fixture trial until Launcher/IconRenderer are audited.
    readonly property int tileSize: 54
    readonly property int iconSize: 48
    readonly property int pitch: 60
    readonly property bool dashReady: dashIcon.status === Image.Ready
    function art(role) {
        return Art.files[role] ? Qt.resolvedUrl("generated/" + Art.files[role]) : ""
    }
    Rectangle {
        anchors.fill: parent
        color: "#3b3037"
    }
    Rectangle {
        anchors.right: parent.right
        width: 1
        height: parent.height
        color: "#292229"
    }
    component Tile: Item {
        id: tile
        required property string iconName
        property bool dash: false
        property bool running: false
        property bool active: false
        width: root.tileSize
        height: root.tileSize
        Image {
            anchors.centerIn: parent
            width: 62; height: 62
            source: root.art("shadow")
            visible: status === Image.Ready
        }
        Rectangle {
            anchors.fill: parent
            radius: 6
            color: tile.active ? "#82543d" : "#4d464b"
        }
        Image { anchors.fill: parent; source: root.art("back"); visible: status === Image.Ready; opacity: 0.8 }
        Kirigami.Icon {
            anchors.centerIn: parent
            width: root.iconSize; height: root.iconSize
            source: tile.iconName
            visible: !tile.dash
        }
        Image { anchors.fill: parent; source: root.art("edge"); visible: status === Image.Ready }
        Image { anchors.fill: parent; source: root.art("shine"); visible: status === Image.Ready }
        // Original running-state marker composition is pending.
        Text {
            visible: tile.running
            anchors.left: parent.left
            anchors.leftMargin: -4
            anchors.verticalCenter: parent.verticalCenter
            text: "▸"
            color: "#f0ede8"
            font.pixelSize: 12
        }
        Text {
            visible: tile.active
            anchors.right: parent.right
            anchors.rightMargin: -4
            anchors.verticalCenter: parent.verticalCenter
            text: "◂"
            color: "#f0ede8"
            font.pixelSize: 12
        }
    }
    Column {
        anchors.top: parent.top
        anchors.topMargin: 3
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: root.pitch-root.tileSize
        Tile {
            id: dashTile
            iconName: ""
            dash: true
            Image {
                id: dashIcon
                anchors.centerIn: parent
                width: root.iconSize; height: root.iconSize
                source: root.art("dash")
                fillMode: Image.PreserveAspectFit
            }
        }
        Repeater {
            model: [
                {icon:"system-file-manager",running:true,active:true},
                {icon:"firefox",running:true,active:false},
                {icon:"utilities-terminal",running:false,active:false},
                {icon:"preferences-system",running:false,active:false}
            ]
            Tile {
                required property var modelData
                iconName: modelData.icon
                running: modelData.running
                active: modelData.active
            }
        }
    }
    Tile {
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 4
        anchors.horizontalCenter: parent.horizontalCenter
        iconName: "user-trash"
    }
}
