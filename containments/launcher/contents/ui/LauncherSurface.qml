import QtQuick
import org.kde.kirigami as Kirigami
import "generated/assets.js" as Art

Item {
    id: root
    implicitWidth: 64
    implicitHeight: 744
    readonly property int tileSize: 54
    readonly property int iconSize: 48
    readonly property int pitch: 59
    property bool liveMode: false
    property var entries: []
    property var availablePins: []
    signal pinLaunchRequested(string id)
    function pinEnabled(id) { return pinRunning(id) || availablePins.indexOf(id)>=0 }
    readonly property int liveSlots: Math.max(0, Math.floor((height - 10 - tileSize - 5*pitch)/pitch))
    function pinned(entry) { return entry.pin !== "" }
    function pinEntries(id) { return entries.filter(e => e.pin === id) }
    function pinRunning(id) { return pinEntries(id).length > 0 }
    function pinActive(id) { return pinEntries(id).some(e => e.active) }
    function requestPin(id) {
        var list = pinEntries(id)
        if (!liveMode) return
        if (!list.length) {
            if (availablePins.indexOf(id)>=0) pinLaunchRequested(id)
            return
        }
        var selected = list.find(e => e.active) || list[0]
        requestTask(selected.key)
    }
    signal taskRequested(int key)
    function requestTask(key) {
        if (liveMode && entries.some(e => e.key === key)) taskRequested(key)
    }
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
        property bool liveTask: false
        property int taskKey: -1
        property var taskIcon: ""
        readonly property bool pin: ["files","firefox","terminal","settings"].indexOf(tileId) >= 0
        readonly property bool ready: tileImage.status === Image.Ready
            && (!running || runningMarker.status === Image.Ready)
            && (!active || activeMarker.status === Image.Ready)
        width: root.tileSize
        height: root.tileSize
        Image {
            id: tileImage
            anchors.centerIn: parent
            width: 62; height: 62
            source: Qt.resolvedUrl("generated/tile-" + (tile.liveTask ? "live-shell" :
                root.liveMode && tile.pin ? tile.tileId + (tile.running ? "-running" : "-stopped") : tile.tileId) + ".png")
            smooth: true
        }
        Kirigami.Icon {
            anchors.centerIn: parent
            width: root.iconSize; height: root.iconSize
            visible: tile.liveTask
            source: tile.taskIcon || "application-x-executable"
        }
        Image {
            anchors.fill: parent
            visible: tile.liveTask
            source: root.art("shine")
        }
        MouseArea {
            anchors.fill: parent
            enabled: root.liveMode && (tile.liveTask || (tile.pin && root.pinEnabled(tile.tileId)))
            onClicked: tile.liveTask ? root.requestTask(tile.taskKey) : root.requestPin(tile.tileId)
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
        Tile { id: app0; tileId: "files"; running: root.liveMode ? root.pinRunning(tileId) : true; active: root.liveMode ? root.pinActive(tileId) : true }
        Tile { id: app1; tileId: "firefox"; running: root.liveMode ? root.pinRunning(tileId) : true; active: root.liveMode && root.pinActive(tileId) }
        Tile { id: app2; tileId: "terminal"; running: root.liveMode && root.pinRunning(tileId); active: root.liveMode && root.pinActive(tileId) }
        Tile { id: app3; tileId: "settings"; running: root.liveMode && root.pinRunning(tileId); active: root.liveMode && root.pinActive(tileId) }
        Repeater {
            model: root.liveMode ? root.entries.filter(e => !root.pinned(e)).slice(0,root.liveSlots) : []
            Tile {
                required property var modelData
                tileId: "live"
                liveTask: true
                taskKey: modelData.key
                taskIcon: modelData.icon
                running: true
                active: modelData.active
            }
        }
    }
    Tile {
        id: trashTile
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 5
        anchors.horizontalCenter: parent.horizontalCenter
        tileId: "trash"
    }
}
