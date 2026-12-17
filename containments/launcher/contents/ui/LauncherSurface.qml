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
    // Vertical wheel over the Workspaces icon: -1 previous, +1 next desktop.
    signal workspaceScrolled(int step)
    signal trashRequested()
    // Live Trash state (Unity TrashLauncherIcon): theme icon name, "" keeps the
    // fixture art. Empty Trash is requested from the Trash quicklist.
    property string trashIconName: ""
    property bool trashEmpty: true
    property bool trashEmptying: false
    signal trashEmptyRequested()
    property bool trashDropEnabled: false
    signal trashDropRequested(var urls)
    signal pinChangeRequested(string id, bool pinned)
    signal pinMoveRequested(string id, int delta)
    signal pinDropRequested(string id, int index)
    // Unity tooltip/quicklist host (C++ Wayland popups); null in fixtures.
    property var popupHost: null
    property bool dashOpen: false
    property var applicationNameFor: function(id) { return "" }
    // Pin reordering (Unity 7.4.5 launcher/Launcher.cpp: ACTION_DRAG_ICON).
    // The persistent order (customPinRows / availablePins) is never changed
    // during the drag: tiles only receive a temporary Translate offset, and the
    // insertion slot is computed from the Column's logical layout, never from
    // animated delegate positions. The dragged icon is a Wayland drag-and-drop
    // icon surface, so the compositor moves it with the pointer, also outside
    // the 64 px launcher. One write (pinDropRequested) happens at the drop.
    readonly property string pinDragMime: "application/x-unityqt-launcher-pin"
    readonly property int dragDeadzone: 15          // MOUSE_DEADZONE
    readonly property int dragHoldInterval: 250     // START_DRAGICON_DURATION
    // Unity's own fixed durations (operator direction: no KDE speed scaling).
    readonly property int reorderDuration: 200  // ANIM_DURATION (CENTER_SAVED)
    readonly property int dragOutDuration: 125  // ANIM_DURATION_SHORT (drag_icon_animation_)
    readonly property bool reorderAnimated: !settlingDrop
    property bool settlingDrop: false
    // Fixtures without a platform drag set this false and deliver drag events themselves.
    property bool systemDrag: true
    property string draggedPin: ""
    property int dragSource: -1      // Repeater index of the dragged pin
    property int dragTarget: -1      // insertion slot in the order without the dragged pin
    property bool dragInside: false
    property bool dropPending: false
    property real draggedCenterY: 0
    property real dragCenterOffset: 0
    property var landing: null       // {identity, centerY}: settle animation after a drop
    property bool dragIconShown: false // the drag icon has replaced the tile
    signal pinDragEvidence(var event)
    function pinRowIndex(identity) {
        for (let i=0;i<customPinRows.length;++i) if (customPinRows[i].identity===identity) return i
        return -1
    }
    // Logical centre of row 0 in launcher coordinates: Column layout plus scroll,
    // no delegate transforms.
    function firstSlotCenter() { return launcherColumn.mapToItem(root,0,tileSize/2).y }
    function slotCenter(index) { return firstSlotCenter()+index*pitch }
    function animatingTiles() {
        let n=0
        for (const repeater of [customRepeater,liveRepeater])
            for (let i=0;i<repeater.count;++i) { const t=repeater.itemAt(i); if (t && t.animating) ++n }
        return n
    }
    // Row offset = removal of the dragged row (closes its slot) + insertion gap
    // at dragTarget. The removal and the target gap animate as a reorder
    // (CENTER_SAVED, 200 ms); leaving or re-entering the launcher collapses or
    // reopens the gap as Unity's dragged icon shrinks (125 ms). Both linear.
    function removalOffset(index) { return dragSource>=0 && index>dragSource ? -pitch : 0 }
    function insertionOffset(index) {
        if (dragSource<0 || index===dragSource) return 0
        return (index<dragSource ? index : index-1)>=dragTarget ? pitch : 0
    }
    readonly property real liveOffset: dragSource>=0 && !dragInside ? -pitch : 0
    function dragEvidence(kind) {
        pinDragEvidence({event:kind,identity:draggedPin,source:dragSource,target:dragTarget,inside:dragInside,
                         duration:reorderDuration})
    }
    function setDragInside(inside) {
        if (dragInside===inside) return
        dragInside=inside
        dragEvidence(inside ? "enter" : "leave")
    }
    function updatePinDrag(centerY) {
        draggedCenterY=centerY
        const n=customRepeater.count
        if (!draggedPin || dragSource<0 || n===0) return
        const target=Math.max(0,Math.min(n-1,Math.round((centerY-firstSlotCenter())/pitch)))
        if (target===dragTarget) return
        dragTarget=target
        dragEvidence("target")
    }
    function beginPinDrag(identity,centerY) {
        if (draggedPin || dropPending || !customPinMode || availablePins.indexOf(identity)<0) return false
        const source=pinRowIndex(identity)
        if (source<0) return false
        closeQuicklist()
        hoverTile(null)
        dragSource=source
        dragTarget=source
        dragInside=true
        draggedPin=identity
        draggedCenterY=centerY
        dragEvidence("start")
        return true
    }
    // pinIds index that places the dragged pin at visible slot `target`
    // (pins absent from the catalog keep their relative position).
    function pinIndexForTarget(identity,target) {
        const ids=availablePins.filter(id=>id!==identity)
        const rows=customPinRows.filter(r=>r.identity!==identity)
        if (!rows.length) return 0
        return target<rows.length ? ids.indexOf(rows[target].identity) : ids.indexOf(rows[rows.length-1].identity)+1
    }
    function resetPinDrag() {
        draggedPin=""
        dragSource=-1
        dragTarget=-1
        dragInside=false
        dropPending=false
        dragIconShown=false
        pendingDrop.stop()
    }
    // commit: dropped on the launcher. Anything else (Escape, drop elsewhere,
    // compositor cancel) restores the original order.
    function finishPinDrag(commit) {
        if (!draggedPin || dropPending) return
        const identity=draggedPin
        const index=pinIndexForTarget(identity,dragTarget)
        const moved=commit && dragInside && dragTarget!==dragSource && index>=0 && index!==availablePins.indexOf(identity)
        landing=dragInside ? {identity:identity,centerY:draggedCenterY} : null
        dragEvidence(moved ? "drop" : commit && dragInside ? "drop-unchanged" : "cancel")
        if (moved) {
            // Keep the gap until the persisted order arrives (one model rebuild).
            dropPending=true
            pendingDrop.restart()
            Qt.callLater(function(){ root.pinDropRequested(identity,index) })
            return
        }
        const tile=tileFor("pin:"+identity)
        resetPinDrag()
        if (tile && landing) tile.land(landing.centerY)
        landing=null
    }
    onCustomPinRowsChanged: {
        if (dropPending) {
            // The new order is in place; the rebuilt delegates sit at their slots.
            settlingDrop=true
            resetPinDrag()
            Qt.callLater(function() {
                root.settlingDrop=false
                const done=root.landing
                root.landing=null
                const tile=done ? root.tileFor("pin:"+done.identity) : null
                if (tile) tile.land(done.centerY)
            })
        } else if (draggedPin) {
            dragSource=pinRowIndex(draggedPin)
            if (dragSource<0) { dragEvidence("abort"); resetPinDrag() }
            else dragTarget=Math.min(dragTarget,customPinRows.length-1)
        }
    }
    Timer {
        // Persistence failed or produced no change: release the gap.
        id: pendingDrop
        interval: 1000
        onTriggered: if (root.dropPending) {
            root.dragEvidence("drop-timeout")
            const tile=root.tileFor("pin:"+root.draggedPin)
            const done=root.landing
            root.resetPinDrag()
            root.landing=null
            if (tile && done) tile.land(done.centerY)
        }
    }
    // Automatic scrolling while the pointer rests in a 24 px edge band
    // (Unity SCROLL_AREA_HEIGHT); runs only there.
    readonly property bool scrollEdge: {
        if (!draggedPin || !dragInside || dropPending || pinFlick.contentHeight<=pinFlick.height) return false
        const top=pinFlick.mapToItem(root,0,0).y
        return draggedCenterY<top+24 || draggedCenterY>top+pinFlick.height-24
    }
    Timer {
        objectName: "launcherScrollTimer"
        interval: 50
        repeat: true
        running: root.scrollEdge
        onTriggered: {
            const top=pinFlick.mapToItem(root,0,0).y
            const direction=root.draggedCenterY<top+24 ? -1 : root.draggedCenterY>top+pinFlick.height-24 ? 1 : 0
            if (!direction) return
            const next=Math.max(0,Math.min(pinFlick.contentHeight-pinFlick.height,pinFlick.contentY+direction*12))
            if (next!==pinFlick.contentY) {
                pinFlick.contentY=next
                root.updatePinDrag(root.draggedCenterY)
            }
        }
    }
    // Carries the system drag. Its image is the dragged tile, grabbed once.
    Item {
        id: dragProxy
        width: root.tileSize
        height: root.tileSize
        visible: false
        Drag.dragType: Drag.Automatic
        Drag.supportedActions: Qt.MoveAction
        Drag.proposedAction: Qt.MoveAction
        Drag.mimeData: ({ [root.pinDragMime]: root.draggedPin })
        Drag.onDragFinished: dropAction => {
            if (root.draggedPin && !root.dropPending) root.finishPinDrag(false)
        }
    }
    function startSystemDrag(tile,hotX,hotY,stillPressed) {
        if (!systemDrag) { dragIconShown=true; return }
        const identity=draggedPin
        // One grab of the existing tile (icon texture, tile art, shine) at the
        // window's device pixel ratio; no per-motion rendering.
        if (!tile.grabToImage(result => {
                if (root.draggedPin!==identity || root.dropPending) return
                if (!stillPressed()) { root.finishPinDrag(false); return }
                dragProxy.Drag.imageSource=result.url
                dragProxy.Drag.hotSpot=Qt.point(hotX,hotY)
                root.dragIconShown=true
                dragProxy.Drag.active=true
            })) finishPinDrag(false)
    }
    DropArea {
        id: pinDropArea
        objectName: "launcherPinDrop"
        anchors.fill: parent
        z: 10
        keys: [root.pinDragMime]
        enabled: root.customPinMode
        onEntered: drag => {
            if (!root.draggedPin || root.dropPending) { drag.accepted=false; return }
            drag.accept(Qt.MoveAction)
            root.setDragInside(true)
            root.updatePinDrag(drag.y+root.dragCenterOffset)
        }
        onPositionChanged: drag => { if (root.draggedPin) root.updatePinDrag(drag.y+root.dragCenterOffset) }
        onExited: if (root.draggedPin && !root.dropPending) root.setDragInside(false)
        onDropped: drop => {
            if (!root.draggedPin || root.dropPending) return
            drop.accept(Qt.MoveAction)
            root.setDragInside(true)
            root.updatePinDrag(drop.y+root.dragCenterOffset)
            root.finishPinDrag(true)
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
            windows: list.map(e=>({key:e.key,caption:e.caption,active:!!e.active,pid:e.pid || 0}))
        },tip.x,tip.y)
    }
    // TrashLauncherIcon::GetMenus, evaluated when the quicklist opens.
    function openTrashQuicklist(anchor) {
        if (!liveMode || !anchor || !popupHost || !trashEnabled) return
        menuIdentity="trash"
        const tip=tipPosition(anchor)
        popupHost.openQuicklist("trash",{kind:"trash",empty:trashEmpty,emptying:trashEmptying},tip.x,tip.y)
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
        function onTrashEmptyRequested() { if (root.trashEnabled) root.trashEmptyRequested() }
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
        // The compositor draws the dragged icon; its own tile is not drawn
        // (Unity RenderArg.skip) until it lands.
        opacity: draggingThis && root.dragIconShown ? 0 : 1
        property int index: -1   // Repeater row (required in the pin and task delegates)
        readonly property real reorderShift: customPinIdentity!=="" ? root.removalOffset(index)+root.insertionOffset(index) : 0
        readonly property real gapShift: customPinIdentity!=="" ? (root.dragInside ? 0 : -root.insertionOffset(index))
                                                                : liveTask ? root.liveOffset : 0
        transform: [
            Translate {
                y: tile.reorderShift
                Behavior on y { enabled: root.reorderAnimated; NumberAnimation { id: shiftAnimation; duration: root.reorderDuration; easing.type: Easing.Linear } }
            },
            Translate {
                y: tile.gapShift
                Behavior on y { enabled: root.reorderAnimated; NumberAnimation { id: gapAnimation; duration: root.dragOutDuration; easing.type: Easing.Linear } }
            },
            Translate { id: landingShift }
        ]
        // Qualification evidence: true while any of this tile's reorder animations runs.
        readonly property bool animating: shiftAnimation.running || gapAnimation.running || landingAnimation.running
        // Unity LauncherDragWindow returns to the icon's slot (quick ease-out).
        function land(centerY) {
            const from=centerY-root.slotCenter(index)
            if (!root.reorderAnimated || Math.abs(from)<1) return
            landingAnimation.from=from
            landingAnimation.restart()
        }
        NumberAnimation {
            id: landingAnimation
            target: landingShift; property: "y"; to: 0
            duration: root.dragOutDuration; easing.type: Easing.OutQuad
        }
        readonly property string pinKey: customPinIdentity || tileId
        readonly property bool customArt: customPinIdentity!=="" && tileId==="live"
        // Trash in live mode: neutral Trash tile without its baked icon, plus
        // the theme's user-trash / user-trash-full icon.
        readonly property bool trashArt: tileId==="trash" && root.liveMode && root.trashIconName!==""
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
            source: Qt.resolvedUrl("generated/tile-" + (tile.trashArt ? "trash-shell" : (tile.liveTask || tile.customArt) ? "live-shell" :
                root.liveMode && tile.pin ? tile.tileId + (tile.running ? "-running" : "-stopped") : tile.tileId) + ".png")
            smooth: true
        }
        Kirigami.Icon {
            anchors.centerIn: parent
            width: root.iconSize; height: root.iconSize
            visible: tile.liveTask || tile.customArt || tile.trashArt
            source: tile.trashArt ? root.trashIconName : tile.taskIcon || "application-x-executable"
        }
        Image {
            anchors.fill: parent
            visible: tile.liveTask || tile.customArt || tile.trashArt
            source: root.art("shine")
        }
        Rectangle {
            anchors.fill: parent
            visible: tile.tileId==="trash" && trashDrop.containsDrag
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
            property point pressLocal: Qt.point(0,0)
            property real centerOffset: 0
            property bool mayDrag: false
            property bool dragConsumed: false
            // A pin owns its pointer grab; ordinary tasks still permit Flickable scrolling.
            preventStealing: tile.customPinIdentity!==""
            onContainsMouseChanged: containsMouse ? root.hoverTile(tile) : root.hoverLeft(tile)
            // Unity Launcher::RecvMouseDrag / MouseDownLogic: an icon drag starts
            // after 15 px on either axis or a 250 ms hold, from the press point.
            function startDrag() {
                if (dragConsumed || !mayDrag) return
                dragConsumed=root.beginPinDrag(tile.customPinIdentity,pressRoot.y+centerOffset)
                if (!dragConsumed) return
                root.dragCenterOffset=centerOffset
                root.startSystemDrag(tile,pressLocal.x,pressLocal.y,function(){ return pointer.pressed })
            }
            Timer {
                id: holdTimer
                interval: root.dragHoldInterval
                onTriggered: if (pointer.pressed) pointer.startDrag()
            }
            onPressed: mouse => {
                if (root.popupHost) root.popupHost.iconClicked()
                dragConsumed=false
                mayDrag=mouse.button===Qt.LeftButton && tile.customPinIdentity!=="" && root.customPinMode
                pressRoot=mapToItem(root,mouse.x,mouse.y)
                pressLocal=Qt.point(mouse.x,mouse.y)
                centerOffset=height/2-mouse.y
                if (mayDrag) holdTimer.restart()
            }
            onPositionChanged: mouse => {
                if (!pressed || !mayDrag) return
                const pos=mapToItem(root,mouse.x,mouse.y)
                if (!dragConsumed && (Math.abs(pos.x-pressRoot.x)>=root.dragDeadzone ||
                                      Math.abs(pos.y-pressRoot.y)>=root.dragDeadzone)) startDrag()
                // Without a platform drag (fixtures) the pointer grab drives the drag.
                if (dragConsumed && !root.systemDrag && root.draggedPin===tile.customPinIdentity) {
                    root.setDragInside(pos.x>=0 && pos.x<root.width && pos.y>=0 && pos.y<root.height)
                    root.updatePinDrag(pos.y+centerOffset)
                }
            }
            onReleased: mouse => {
                holdTimer.stop()
                if (dragConsumed && !root.systemDrag && root.draggedPin===tile.customPinIdentity)
                    root.finishPinDrag(true)
                mayDrag=false
            }
            onCanceled: {
                holdTimer.stop()
                // A platform drag takes the pointer grab; it ends in Drag.onDragFinished.
                if (dragConsumed && !root.systemDrag && root.draggedPin===tile.customPinIdentity)
                    root.finishPinDrag(false)
                mayDrag=false
            }
            enabled: root.liveMode && (tile.tileId==="dash" || (tile.tileId==="trash" && root.trashEnabled) || tile.liveTask || (tile.pin && root.pinEnabled(tile.pinKey)))
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            onClicked: mouse => {
                if (dragConsumed) return
                if (tile.tileId==="trash" && mouse.button===Qt.RightButton) {
                    root.openTrashQuicklist(tile)
                    return
                }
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
        objectName: "launcherPinFlick"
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
                    required index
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
                    required index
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
            // Desktop navigation as in Plasma's Pager: 120 angle units (one
            // conventional detent) per step, so high-resolution wheels
            // accumulate partial deltas. A touchpad gesture switches at most
            // once and kinetic momentum is ignored. Horizontal scrolling is
            // passed on untouched; vertical scrolling is always consumed.
            property real wheelRemainder: 0
            property double wheelTime: 0
            property bool wheelGestureUsed: false
            onWheel: wheel => {
                const dy=wheel.angleDelta.y
                const now=Date.now()
                const touchpad=wheel.phase!==Qt.NoScrollPhase || wheel.pixelDelta.y!==0
                if (wheel.phase===Qt.ScrollBegin || wheel.phase===Qt.ScrollEnd || now-wheelTime>(touchpad?300:1000)) {
                    wheelRemainder=0
                    wheelGestureUsed=false
                }
                wheelTime=now
                if (dy===0 || Math.abs(wheel.angleDelta.x)>Math.abs(dy)) {
                    wheel.accepted=false
                    return
                }
                wheel.accepted=true
                if (wheel.phase===Qt.ScrollMomentum || (touchpad && wheelGestureUsed)) return
                if (wheelRemainder!==0 && (wheelRemainder>0)!==(dy>0)) wheelRemainder=0
                wheelRemainder+=dy
                let steps=0
                while (Math.abs(wheelRemainder)>=120) {
                    const up=wheelRemainder>0
                    wheelRemainder+=up?-120:120
                    steps+=up?-1:1
                }
                if (touchpad && steps!==0) {
                    steps=steps<0?-1:1
                    wheelRemainder=0
                    wheelGestureUsed=true
                }
                for (; steps!==0; steps+=steps<0?1:-1) root.workspaceScrolled(steps<0?-1:1)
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
