import QtQuick
import QtQuick.Controls as Controls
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
    signal dashRequested()
    function requestDash() {
        if (liveMode && dashReady) {
            quicklist.close()
            dashRequested()
        }
    }
    signal windowSelected(int key)
    signal windowCloseRequested(int key)
    readonly property var liveGroups: groupWindows(entries)
    function groupWindows(list) {
        var groups=[]
        for (var e of list) {
            if (e.pin) continue
            var identity=e.appId ? "app:"+e.appId.toLowerCase().replace(/\.desktop$/,"") : "window:"+e.key
            var group=groups.find(g => g.identity===identity)
            if (!group) {
                group={identity:identity,windows:[],icon:e.icon,active:false}
                groups.push(group)
            }
            group.windows.push(e)
            group.active=group.active || e.active
        }
        return groups
    }
    function entriesFor(identity) {
        if (identity.startsWith("pin:")) return pinEntries(identity.slice(4))
        var group=liveGroups.find(g => g.identity===identity)
        return group ? group.windows : []
    }
    property string menuIdentity: ""
    readonly property var menuWindows: entriesFor(menuIdentity)
    readonly property bool quicklistOpen: quicklist.visible
    function openQuicklist(identity, anchor) {
        if (!liveMode || !anchor) return
        menuIdentity=identity
        var pos=anchor.mapToItem(root,anchor.width+5,0)
        quicklist.x=pos.x
        quicklist.y=pos.y
        quicklist.open()
    }
    function openGroup(identity) {
        for (var i=0;i<liveRepeater.count;++i) {
            var tile=liveRepeater.itemAt(i)
            if (tile && tile.groupIdentity===identity) { openQuicklist(identity,tile);return }
        }
    }
    function chooseWindow(key) {
        if (!menuWindows.some(e => e.key===key)) return
        quicklist.close()
        Qt.callLater(function(){ if(entries.some(e=>e.key===key)) windowSelected(key) })
    }
    function closeGroup() {
        var keys=menuWindows.map(e=>e.key)
        quicklist.close()
        Qt.callLater(function(){ for (var key of keys) if(entries.some(e=>e.key===key)) windowCloseRequested(key) })
    }
    function captureQuicklist(callback) {
        return quicklist.visible && quicklist.contentItem
            ? quicklist.contentItem.grabToImage(callback) : false
    }
    Controls.Menu {
        id: quicklist
        parent: root
        popupType: Controls.Popup.Window
        width: 240
        // Native menu is a functional baseline; historical Unity styling is pending.
        Instantiator {
            model: root.menuWindows
            delegate: Controls.MenuItem {
                required property var modelData
                text: modelData.caption
                onTriggered: root.chooseWindow(modelData.key)
            }
            onObjectAdded: (index, object) => quicklist.insertItem(index,object)
            onObjectRemoved: (index, object) => quicklist.removeItem(object)
        }
        Controls.MenuItem {
            text: "Open"
            visible: root.menuIdentity.startsWith("pin:") && root.menuWindows.length===0
            height: visible ? implicitHeight : 0
            enabled: visible && root.pinEnabled(root.menuIdentity.slice(4))
            onTriggered: root.requestPin(root.menuIdentity.slice(4))
        }
        Controls.MenuItem {
            text: "Quit"
            enabled: root.menuWindows.length>0
            visible: enabled
            height: visible ? implicitHeight : 0
            onTriggered: root.closeGroup()
        }
    }
    function pinEnabled(id) { return pinRunning(id) || availablePins.indexOf(id)>=0 }
    readonly property int liveSlots: Math.max(0, Math.floor((height - 10 - tileSize - 5*pitch)/pitch))
    function pinned(entry) { return entry.pin !== "" }
    function pinEntries(id) { return entries.filter(e => e.pin === id) }
    function pinRunning(id) { return pinEntries(id).length > 0 }
    function pinActive(id) { return pinEntries(id).some(e => e.active) }
    function requestPin(id, anchor) {
        var list = pinEntries(id)
        if (!liveMode) return
        if (!list.length) {
            if (availablePins.indexOf(id)>=0) pinLaunchRequested(id)
            return
        }
        if (list.length>1 && anchor) {
            openQuicklist("pin:"+id,anchor)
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
        property string groupIdentity: pin ? "pin:"+tileId : ""
        property var groupWindows: liveTask ? root.entriesFor(groupIdentity) : pin ? root.pinEntries(tileId) : []
        readonly property int markerCount: running ? Math.max(1,Math.min(3,groupWindows.length)) : 0
        readonly property bool pin: ["files","firefox","terminal","settings"].indexOf(tileId) >= 0
        readonly property bool ready: tileImage.status === Image.Ready
            && (!running || (markerCount===1 ? runningMarker.status === Image.Ready : pipProbe.status===Image.Ready))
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
            enabled: root.liveMode && (tile.tileId==="dash" || tile.liveTask || (tile.pin && root.pinEnabled(tile.tileId)))
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            onClicked: mouse => {
                if (tile.tileId==="dash") {
                    if (mouse.button===Qt.LeftButton) root.requestDash()
                    return
                }
                if (mouse.button===Qt.RightButton || (tile.liveTask && tile.groupWindows.length>1)) {
                    root.openQuicklist(tile.groupIdentity,tile)
                } else if (tile.liveTask) root.requestTask(tile.groupWindows[0].key)
                else root.requestPin(tile.tileId,tile)
            }
        }
        Image {
            id: runningMarker
            visible: tile.markerCount===1
            x: -(root.width-root.tileSize)/2
            anchors.verticalCenter: parent.verticalCenter
            width: 10; height: 19
            source: root.art("running")
            fillMode: Image.PreserveAspectFit
        }
        Image { id: pipProbe; source: root.art("pip"); visible: false }
        Repeater {
            model: tile.markerCount>1 ? tile.markerCount : 0
            Image {
                required property int index
                x: -(root.width-root.tileSize)/2
                y: (tile.height-height)/2 + (tile.markerCount===2 ? (index===0?-2:2) : (index-1)*4)
                width: 10; height: 19
                source: root.art("pip")
                fillMode: Image.PreserveAspectFit
            }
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
            id: liveRepeater
            model: root.liveMode ? root.liveGroups.slice(0,root.liveSlots) : []
            Tile {
                required property var modelData
                tileId: "live"
                liveTask: true
                groupIdentity: modelData.identity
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
