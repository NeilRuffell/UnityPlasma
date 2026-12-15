import QtQuick
import "generated/assets.js" as Art

Item {
    id: root
    implicitWidth: 64
    implicitHeight: 744
    readonly property int tileSize: 54
    readonly property int iconSize: 48
    readonly property int pitch: 59
    readonly property bool dashReady: dashTile.ready
    readonly property bool allTilesReady: dashTile.ready && trashTile.ready &&
        app0.ready && app1.ready && app2.ready && app3.ready
    function art(role) {
        return Art.files[role] ? Qt.resolvedUrl("generated/" + Art.files[role]) : ""
    }
    Rectangle {
        anchors.fill: parent
        color: "#3b3037" // fixed provisional background, not wallpaper-derived
    }
    Rectangle {
        anchors.right: parent.right
        width: 1
        height: parent.height
        color: "#292229"
    }
    component Tile: Item {
        id: tile
        required property string tileId
        property bool running: false
        property bool active: false
        readonly property bool ready: tileImage.status === Image.Ready
            && (!running || runningMarker.status === Image.Ready)
            && (!active || activeMarker.status === Image.Ready)
        width: root.tileSize
        height: root.tileSize
        Image {
            id: tileImage
            anchors.centerIn: parent
            width: 62; height: 62
            source: Qt.resolvedUrl("generated/tile-" + tile.tileId + ".png")
            smooth: true
        }
        Image {
            id: runningMarker
            visible: tile.running
            x: -(root.width-root.tileSize)/2
            anchors.verticalCenter: parent.verticalCenter
            width: 10; height: 19
            source: root.art("running")
            fillMode: Image.PreserveAspectFit
        }
        Image {
            id: activeMarker
            visible: tile.active
            x: tile.width + (root.width-root.tileSize)/2-width
            anchors.verticalCenter: parent.verticalCenter
            width: 10; height: 19
            source: root.art("active")
            fillMode: Image.PreserveAspectFit
        }
    }
    Column {
        anchors.top: parent.top
        anchors.topMargin: 5
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: root.pitch-root.tileSize
        Tile { id: dashTile; tileId: "dash" }
        Tile { id: app0; tileId: "files"; running: true; active: true }
        Tile { id: app1; tileId: "firefox"; running: true }
        Tile { id: app2; tileId: "terminal" }
        Tile { id: app3; tileId: "settings" }
    }
    Tile {
        id: trashTile
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 5
        anchors.horizontalCenter: parent.horizontalCenter
        tileId: "trash"
    }
}
