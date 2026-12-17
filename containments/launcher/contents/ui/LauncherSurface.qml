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
    property color launcherBackgroundColor: "#3b3037"
    property var entries: []
    property var availablePins: []
    property bool customPinMode: false
    property bool windowSpreadEnabled: false
    signal windowSpreadRequested(string identity,var keys)
    property var customPinRows: []
    property var pinIdentityForApp: function(id) { return "" }
    property bool trashEnabled: false
    property bool workspaceEnabled: false
    property int workspaceNumber: 0
    property string workspaceName: ""
    signal workspacesRequested(int y)
    signal trashRequested()
    property bool trashDropEnabled: false
    signal trashDropRequested(var urls)
    signal pinChangeRequested(string id, bool pinned)
    signal pinMoveRequested(string id, int delta)
    signal pinDropRequested(string id, int index)
    // Unity tooltip/quicklist host (C++ Wayland popups); null in fixtures.
    property var popupHost: null
    property bool dashOpen: false
    property var applicationNameFor: function(id) { return "" }
    property string draggedPin: ""
    property int dragTarget: -1
    property real draggedCenterY: 0
    function updatePinDrag(centerY) {
        draggedCenterY=centerY
        const first=customRepeater.itemAt(0)
        if (!first || !draggedPin || customRepeater.count===0) {
            dragTarget=-1
            return
        }
        const firstCenter=first.mapToItem(root,0,first.height/2).y
        dragTarget=Math.max(0,Math.min(customRepeater.count-1,
                                     Math.round((centerY-firstCenter)/pitch)))
    }
    function beginPinDrag(identity,centerY) {
        if (!customPinMode || availablePins.indexOf(identity)<0) return false
        closeQuicklist()
        hoverTile(null)
        draggedPin=identity
        updatePinDrag(centerY)
        return true
    }
    function finishPinDrag(commit) {
        const identity=draggedPin
        const target=dragTarget
        draggedPin=""
        dragTarget=-1
        if (commit && identity && target>=0 && target!==availablePins.indexOf(identity))
            Qt.callLater(function(){ root.pinDropRequested(identity,target) })
    }
    Timer {
        interval: 50
        repeat: true
        running: root.draggedPin!=="" && pinFlick.contentHeight>pinFlick.height
        onTriggered: {
            const top=pinFlick.mapToItem(root,0,0).y
            const bottom=top+pinFlick.height
            const direction=root.draggedCenterY<top+24 ? -1 : root.draggedCenterY>bottom-24 ? 1 : 0
            if (!direction) return
            const next=Math.max(0,Math.min(pinFlick.contentHeight-pinFlick.height,pinFlick.contentY+direction*12))
            if (next!==pinFlick.contentY) {
                pinFlick.contentY=next
                root.updatePinDrag(root.draggedCenterY)
            }
        }
    }
    signal pinLaunchRequested(string id)
    signal dashRequested()
    function requestDash() {
        if (liveMode && dashReady) {
            closeQuicklist()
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
                group={identity:identity,windows:[],icon:e.icon,iconQuality:e.iconQuality || 0,active:false}
                groups.push(group)
            }
            if ((e.iconQuality || 0)>group.iconQuality) {
                group.icon=e.icon
                group.iconQuality=e.iconQuality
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
    readonly property bool quicklistOpen: !!popupHost && popupHost.quicklistVisible
    function closeQuicklist() { if (popupHost) popupHost.closeQuicklist() }
    // Unity LauncherIcon::GetTipPosition: icon centre x + icon_size/2 + 1, centre y.
    function tipPosition(item) {
        const c=item.mapToItem(root,item.width/2,item.height/2)
        return Qt.point(Math.round(c.x+iconSize/2+1),Math.round(c.y))
    }
    function desktopIdFor(identity) {
        if (identity.startsWith("pin:")) return identity.slice(4)
        const list=entriesFor(identity)
        return list.length ? pinIdentityForApp(list[0].appId) : ""
    }
    function openQuicklist(identity, anchor) {
        if (!liveMode || !anchor || !popupHost || !identity) return
        menuIdentity=identity
        const desktopId=desktopIdFor(identity)
        const list=entriesFor(identity)
        const tip=tipPosition(anchor)
        popupHost.openQuicklist(identity,{
            name: applicationNameFor(desktopId) || anchor.tooltipName || "",
            desktopId: customPinMode ? desktopId : "",
            pinned: availablePins.indexOf(desktopId)>=0,
            running: list.length>0,
            windows: list.map(e=>({key:e.key,caption:e.caption,active:!!e.active}))
        },tip.x,tip.y)
    }
    function tileFor(identity) {
        for (const repeater of [customRepeater,liveRepeater]) {
            for (let i=0;i<repeater.count;++i) {
                const tile=repeater.itemAt(i)
                if (tile && tile.groupIdentity===identity) return tile
            }
        }
        return null
    }
    function openGroup(identity) {
        const tile=tileFor(identity)
        if (tile) openQuicklist(identity,tile)
    }
    function requestGroup(identity,anchor) {
        const group=entriesFor(identity)
        if (windowSpreadEnabled && group.length>1) {
            closeQuicklist()
            windowSpreadRequested(identity,group.map(e=>e.key))
        } else openQuicklist(identity,anchor)
    }
    // Unity's bold application row activates the icon like a primary click.
    function activateGroup(identity) {
        const tile=tileFor(identity)
        if (tile) tile.activate()
    }
    function chooseWindow(key) {
        if (!entries.some(e => e.key===key)) return
        closeQuicklist()
        Qt.callLater(function(){ if(entries.some(e=>e.key===key)) windowSelected(key) })
    }
    function closeGroup(identity) {
        var keys=entriesFor(identity===undefined ? menuIdentity : identity).map(e=>e.key)
        closeQuicklist()
        Qt.callLater(function(){ for (var key of keys) if(entries.some(e=>e.key===key)) windowCloseRequested(key) })
    }
    Connections {
        target: root.popupHost
        ignoreUnknownSignals: true
        function onWindowRequested(key) { root.chooseWindow(key) }
        function onApplicationRequested(identity) { root.activateGroup(identity) }
        function onPinRequested(id,pinned) { if (id) root.pinChangeRequested(id,pinned) }
        function onQuitRequested(identity) { root.closeGroup(identity) }
    }
    // TooltipManager input: the icon under the pointer.
    property Item hoveredTile: null
    function hoverTile(item) {
        hoveredTile=item
        if (!popupHost) return
        if (!item || draggedPin) { popupHost.hoverIcon("","",0,0,false); return }
        const tip=tipPosition(item)
        popupHost.hoverIcon(item.hoverId,item.tooltipName,tip.x,tip.y,item.hoverId==="dash" && dashOpen)
    }
    function hoverLeft(item) { if (hoveredTile===item) hoverTile(null) }
    function refreshHover() { if (hoveredTile) hoverTile(hoveredTile) }
    onDraggedPinChanged: if (draggedPin) hoverTile(null)
    HoverHandler {
        id: launcherHover
        enabled: !!root.popupHost
        onHoveredChanged: if (!hovered && root.popupHost) { root.hoveredTile=null; root.popupHost.launcherHovered(false) }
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
            requestGroup("pin:"+id,anchor)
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
    property int pinGeneration: 0
    function customTilesReady() {
        const generation=pinGeneration
        if (customRepeater.count!==customPinRows.length) return false
        for (let i=0;i<customRepeater.count;++i) {
            const tile=customRepeater.itemAt(i)
            if (!tile || !tile.ready) return false
        }
        return true
    }
    readonly property bool allTilesReady: dashTile.ready && trashTile.ready &&
        (customPinMode ? customTilesReady() : app0.ready && app1.ready && app2.ready && app3.ready)
    function art(role) {
        return Art.files[role] ? Qt.resolvedUrl("generated/" + Art.files[role]) : ""
    }
    Rectangle {
        anchors.fill: parent
        color: root.launcherBackgroundColor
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
        property string displayName: ""
        readonly property string tooltipName: displayName || (tileId === "dash" ? "Dash" :
            tileId === "trash" ? "Trash" : root.applicationNameFor(root.desktopIdFor(groupIdentity)) ||
            (groupWindows.length ? groupWindows[0].caption : ""))
        readonly property string hoverId: groupIdentity || tileId
        // Primary activation, shared by the pointer and the quicklist identity row.
        function activate() {
            if (tileId==="dash") root.requestDash()
            else if (tileId==="trash") root.trashRequested()
            else if (liveTask && groupWindows.length>1) root.requestGroup(groupIdentity,tile)
            else if (liveTask) root.requestTask(groupWindows[0].key)
            else root.requestPin(pinKey,tile)
        }
        property string customPinIdentity: ""
        readonly property bool draggingThis: customPinIdentity!=="" && root.draggedPin===customPinIdentity
        readonly property bool dropTarget: customPinIdentity!=="" && root.draggedPin!=="" &&
            root.dragTarget===root.availablePins.indexOf(customPinIdentity)
        opacity: draggingThis ? 0.5 : 1
        readonly property string pinKey: customPinIdentity || tileId
        readonly property bool customArt: customPinIdentity!=="" && tileId==="live"
        property string groupIdentity: pin ? "pin:"+pinKey : ""
        property var groupWindows: liveTask ? root.entriesFor(groupIdentity) : pin ? root.pinEntries(pinKey) : []
        readonly property int markerCount: running ? Math.max(1,Math.min(3,groupWindows.length)) : 0
        readonly property bool pin: customPinIdentity!=="" || ["files","firefox","terminal","settings"].indexOf(tileId) >= 0
        readonly property bool ready: tileImage.status === Image.Ready
            && (!running || (markerCount===1 ? runningMarker.status === Image.Ready : pipProbe.status===Image.Ready))
            && (!active || activeMarker.status === Image.Ready)
        width: root.tileSize
        height: root.tileSize
        Image {
            id: tileImage
            anchors.centerIn: parent
            width: 62; height: 62
            source: Qt.resolvedUrl("generated/tile-" + ((tile.liveTask || tile.customArt) ? "live-shell" :
                root.liveMode && tile.pin ? tile.tileId + (tile.running ? "-running" : "-stopped") : tile.tileId) + ".png")
            smooth: true
        }
        Kirigami.Icon {
            anchors.centerIn: parent
            width: root.iconSize; height: root.iconSize
            visible: tile.liveTask || tile.customArt
            source: tile.taskIcon || "application-x-executable"
        }
        Image {
            anchors.fill: parent
            visible: tile.liveTask || tile.customArt
            source: root.art("shine")
        }
        Rectangle {
            anchors.fill: parent
            visible: tile.dropTarget || (tile.tileId==="trash" && trashDrop.containsDrag)
            color: "transparent"
            border.color: Kirigami.Theme.highlightColor
            border.width: 2
            radius: 4
        }
        DropArea {
            id: trashDrop
            objectName: tile.tileId==="trash" ? "launcherTrashDrop" : ""
            anchors.fill: parent
            enabled: tile.tileId==="trash" && root.trashDropEnabled
            onEntered: drag => {
                if (!drag.hasUrls || !drag.urls.length || !(drag.supportedActions & Qt.MoveAction)
                    || drag.urls.some(url => !String(url).startsWith("file:///")))
                    drag.accepted=false
            }
            onDropped: drop => {
                if (!drop.hasUrls || !drop.urls.length || !(drop.supportedActions & Qt.MoveAction)
                    || drop.urls.some(url => !String(url).startsWith("file:///"))) return
                const urls=Array.from(drop.urls)
                drop.accept(Qt.MoveAction)
                Qt.callLater(function() { root.trashDropRequested(urls) })
            }
        }
        MouseArea {
            id: pointer
            anchors.fill: parent
            hoverEnabled: root.liveMode
            property point pressRoot: Qt.point(0,0)
            property real centerOffset: 0
            property bool mayDrag: false
            property bool dragConsumed: false
            // A pin owns its pointer grab; ordinary tasks still permit Flickable scrolling.
            preventStealing: tile.customPinIdentity!==""
            onContainsMouseChanged: containsMouse ? root.hoverTile(tile) : root.hoverLeft(tile)
            onPressed: mouse => {
                if (root.popupHost) root.popupHost.iconClicked()
                dragConsumed=false
                mayDrag=mouse.button===Qt.LeftButton && tile.customPinIdentity!==""
                pressRoot=mapToItem(root,mouse.x,mouse.y)
                centerOffset=height/2-mouse.y
            }
            onPositionChanged: mouse => {
                if (!pressed || !mayDrag) return
                const pos=mapToItem(root,mouse.x,mouse.y)
                const dx=pos.x-pressRoot.x, dy=pos.y-pressRoot.y
                if (!dragConsumed && dx*dx+dy*dy>=64)
                    dragConsumed=root.beginPinDrag(tile.customPinIdentity,pos.y+centerOffset)
                if (dragConsumed && root.draggedPin===tile.customPinIdentity)
                    root.updatePinDrag(pos.y+centerOffset)
            }
            onReleased: mouse => {
                if (dragConsumed && root.draggedPin===tile.customPinIdentity) {
                    const pos=mapToItem(root,mouse.x,mouse.y)
                    root.updatePinDrag(pos.y+centerOffset)
                    root.finishPinDrag(true)
                }
                mayDrag=false
            }
            onCanceled: {
                if (dragConsumed && root.draggedPin===tile.customPinIdentity)
                    root.finishPinDrag(false)
                mayDrag=false
            }
            enabled: root.liveMode && (tile.tileId==="dash" || (tile.tileId==="trash" && root.trashEnabled) || tile.liveTask || (tile.pin && root.pinEnabled(tile.pinKey)))
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            onClicked: mouse => {
                if (dragConsumed) return
                if (tile.tileId==="dash" || tile.tileId==="trash") {
                    if (mouse.button===Qt.LeftButton) tile.activate()
                    return
                }
                if (mouse.button===Qt.RightButton) root.openQuicklist(tile.groupIdentity,tile)
                else tile.activate()
            }
        }
        Accessible.role: Accessible.Button
        Accessible.name: tooltipName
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
    Tile {
        id: dashTile
        anchors.top: parent.top
        anchors.topMargin: 5
        anchors.horizontalCenter: parent.horizontalCenter
        tileId: "dash"
    }
    Flickable {
        id: pinFlick
        anchors.top: dashTile.bottom
        anchors.topMargin: root.pitch-root.tileSize
        anchors.bottom: workspaceButton.visible ? workspaceButton.top : trashTile.top
        anchors.bottomMargin: 5
        width: parent.width
        contentWidth: width
        contentHeight: launcherColumn.height
        interactive: root.customPinMode && contentHeight>height
        clip: root.customPinMode
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick
        onContentYChanged: Qt.callLater(root.refreshHover)
        Column {
            id: launcherColumn
            x: (root.width-width)/2
            spacing: root.pitch-root.tileSize
            Tile { id: app0; visible: !root.customPinMode; tileId: "files"; running: root.liveMode ? root.pinRunning(tileId) : true; active: root.liveMode ? root.pinActive(tileId) : true }
            Tile { id: app1; visible: !root.customPinMode; tileId: "firefox"; running: root.liveMode ? root.pinRunning(tileId) : true; active: root.liveMode && root.pinActive(tileId) }
            Tile { id: app2; visible: !root.customPinMode; tileId: "terminal"; running: root.liveMode && root.pinRunning(tileId); active: root.liveMode && root.pinActive(tileId) }
            Tile { id: app3; visible: !root.customPinMode; tileId: "settings"; running: root.liveMode && root.pinRunning(tileId); active: root.liveMode && root.pinActive(tileId) }
            Repeater {
                id: customRepeater
                model: root.customPinMode ? root.customPinRows : []
                onItemAdded: (index,item) => root.pinGeneration++
                onItemRemoved: (index,item) => root.pinGeneration++
                Tile {
                    required property var modelData
                    tileId: modelData.role || "live"
                    customPinIdentity: modelData.identity
                    displayName: modelData.name || ""
                    taskIcon: modelData.icon
                    running: root.pinRunning(pinKey)
                    active: root.pinActive(pinKey)
                }
            }
            Repeater {
                id: liveRepeater
                model: root.liveMode ? (root.customPinMode ? root.liveGroups : root.liveGroups.slice(0,root.liveSlots)) : []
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
    }
    Item {
        id: workspaceButton
        visible: root.workspaceEnabled
        width: root.tileSize
        height: root.tileSize
        anchors.bottom: trashTile.top
        anchors.bottomMargin: root.pitch-root.tileSize
        anchors.horizontalCenter: parent.horizontalCenter
        Image {
            anchors.centerIn: parent
            width: 62; height: 62
            source: Qt.resolvedUrl("generated/tile-live-shell.png")
        }
        Kirigami.Icon {
            anchors.centerIn: parent
            width: 40; height: 40
            source: "view-grid"
        }
        Rectangle {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 3
            width: 22; height: 17
            radius: 3
            color: "#393139"
            Text {
                anchors.centerIn: parent
                text: root.workspaceNumber
                color: "#ffffff"
                font.bold: true
            }
        }
        readonly property string tooltipName: "Workspace: "+root.workspaceName
        readonly property string hoverId: "workspaces"
        Accessible.role: Accessible.Button
        Accessible.name: "Workspaces"
        Accessible.onPressAction: root.workspacesRequested(Math.round(y))
        MouseArea {
            id: workspaceMouse
            anchors.fill: parent
            hoverEnabled: true
            onContainsMouseChanged: containsMouse ? root.hoverTile(workspaceButton) : root.hoverLeft(workspaceButton)
            onPressed: if (root.popupHost) root.popupHost.iconClicked()
            onClicked: root.workspacesRequested(Math.round(workspaceButton.y))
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
