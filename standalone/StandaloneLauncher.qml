import QtQuick
import QtQuick.Window

LauncherSurface {
    id: surface
    liveMode: true
    launcherBackgroundColor: unityWallpaperController ? unityWallpaperController.launcherColor : "#3b3037"
    // Exact desktop-entry aliases only; no shell command parsing or guessed launches.
    readonly property var defaultPinAliases: ({
        files: ["org.kde.dolphin", "dolphin"],
        firefox: ["firefox", "org.mozilla.firefox", "firefox_firefox"],
        terminal: ["org.kde.konsole", "konsole"],
        settings: ["systemsettings", "org.kde.systemsettings"]
    })
    function normalizeIdentity(id) {
        return String(id || "").toLowerCase().replace(/\.desktop$/, "")
    }
    function roleForApp(id) {
        const name=normalizeIdentity(id)
        for (const pin of Object.keys(defaultPinAliases))
            if (defaultPinAliases[pin].indexOf(name)>=0) return pin
        return ""
    }
    function identityForApp(id) {
        if (!unityNativeActions || !unityApplications) return ""
        const name=normalizeIdentity(id)
        if (!name) return ""
        const catalog=unityApplications.catalog
        const exact=catalog.find(e=>normalizeIdentity(e.identity)===name)
        if (exact) return exact.identity
        const matches=catalog.filter(e=>normalizeIdentity(e.startupWMClass)===name)
        if (matches.length===1) return matches[0].identity
        const role=roleForApp(id)
        if (!role) return ""
        // Match a known alias only when no exact desktop ID was published.
        for (const alias of defaultPinAliases[role]) {
            const row=catalog.find(e=>normalizeIdentity(e.identity)===alias)
            if (row) return row.identity
        }
        return ""
    }
    readonly property var pinnedIds: unityNativeActions && unityApplications ? unityApplications.pinIds : []
    customPinMode: unityNativeActions
    popupHost: typeof unityLauncherPopups !== "undefined" ? unityLauncherPopups : null
    // Plasma's own MPRIS model for quicklist media controls. Optional: a
    // missing module leaves the Loader empty and removes nothing else.
    Loader {
        id: mediaPlayersLoader
        active: !!surface.popupHost
        source: "LauncherMediaPlayers.qml"
        onStatusChanged: if (status===Loader.Error) console.info("UNITYQT_APPLICATION_SERVICE_UNAVAILABLE media")
    }
    Binding { when: !!surface.popupHost; target: surface.popupHost; property: "mediaPlayers"; value: mediaPlayersLoader.item }
    dashOpen: !!unityDashWindow && unityDashWindow.visible
    applicationNameFor: function(id) {
        if (!id || !unityApplications) return ""
        const row=unityApplications.catalog.find(e=>e.identity===id)
        return row ? row.name : ""
    }
    windowSpreadEnabled: unityNativeActions
    property int pendingSpread: 0
    property string pendingSpreadIdentity: ""
    onWindowSpreadRequested: (identity,keys) => {
        if (pendingSpread) return
        const request=unityWindowBackend.spread(keys)
        if (!request) { openGroup(identity); return }
        pendingSpread=request
        pendingSpreadIdentity=identity
    }
    Connections {
        target: unityWindowBackend
        function onSpreadFinished(requestId,accepted) {
            if (requestId!==surface.pendingSpread) return
            const identity=surface.pendingSpreadIdentity
            surface.pendingSpread=0
            surface.pendingSpreadIdentity=""
            if (!accepted) surface.openGroup(identity)
        }
    }
    customPinRows: {
        if (!customPinMode || !unityApplications) return []
        const rows=[]
        for (const id of pinnedIds) {
            const row=unityApplications.catalog.find(e=>e.identity===id)
            if (row) rows.push({identity:id,role:roleForApp(id),icon:row.icon,name:row.name})
        }
        return rows
    }
    pinIdentityForApp: function(id) { return identityForApp(id) }
    workspaceEnabled: unityNativeActions && !!unityWorkspaces && unityWorkspaces.available
    workspaceNumber: workspaceEnabled ? unityWorkspaces.currentNumber : 0
    workspaceName: workspaceEnabled ? unityWorkspaces.currentName : ""
    onWorkspaceScrolled: step => {
        if (workspaceEnabled) unityWorkspaces.navigate(step)
    }
    onWorkspacesRequested: y => {
        if (workspaceEnabled && unityWorkspaceMenu) unityWorkspaceMenu.openAt(y)
    }
    trashEnabled: unityNativeActions
    trashDropEnabled: unityNativeActions && typeof unityDesktopFiles !== "undefined" && !!unityDesktopFiles
    onTrashDropRequested: urls => { if (trashDropEnabled) unityDesktopFiles.trashUrls(urls) }
    onTrashRequested: if (unityNativeActions && unityApplications) unityApplications.openTrash()
    readonly property bool trashStateAvailable: typeof unityTrash !== "undefined" && !!unityTrash
    trashIconName: trashStateAvailable && unityTrash.ready ? unityTrash.iconName : ""
    trashEmpty: !trashStateAvailable || unityTrash.empty
    trashEmptying: trashStateAvailable && unityTrash.emptying
    onTrashEmptyRequested: if (unityNativeActions && trashStateAvailable) unityTrash.emptyTrash()
    onPinChangeRequested: (id,pinned) => {
        if (unityNativeActions && unityApplications) unityApplications.setPinned(id,pinned)
    }
    // Reorder evidence: one journal line per drag state change (start, slot
    // change, leave/enter, drop/cancel), never per pointer motion. Per drag,
    // frames are counted until 1.1 s after the last animation could have
    // ended. In the final second, frames are attributed: a reorder animation
    // still running (animatingTiles, measured directly), or another launcher
    // change (windows/markers, hover, pin rows) that legitimately redraws.
    onPinDragEvidence: event => {
        console.info("UNITYQT_LAUNCHER_DRAG "+JSON.stringify(Object.assign({output:String(surface.Screen.name||"")},event)))
        if (event.event==="start") dragFrames.begin()
        else if (["drop","drop-unchanged","cancel","drop-timeout","abort"].indexOf(event.event)>=0) dragFrames.end()
    }
    QtObject {
        id: dragFrames
        property bool active: false
        property double started: 0
        property double last: 0
        property double settleFrom: 0
        property int frames: 0
        property int settledFrames: 0
        property int settledAnimatingFrames: 0
        property var otherChanges: ({})
        property double maxInterval: 0
        function begin() {
            settle.stop()
            active=true; started=Date.now(); last=0; frames=0; settledFrames=0; settledAnimatingFrames=0
            maxInterval=0; settleFrom=0; otherChanges={}
        }
        function end() {
            if (!active) return
            settle.interval=Math.max(surface.reorderDuration,surface.dragOutDuration)+1100
            settleFrom=Date.now()+settle.interval-1000
            settle.restart()
        }
        function settling() { return active && settleFrom && Date.now()>=settleFrom }
        function change(kind) {
            if (!settling()) return
            const c=Object.assign({},otherChanges); c[kind]=(c[kind]||0)+1; otherChanges=c
        }
        function frame() {
            const now=Date.now()
            if (last) maxInterval=Math.max(maxInterval,now-last)
            last=now
            frames++
            if (settleFrom && now>=settleFrom) {
                settledFrames++
                if (surface.animatingTiles()>0) settledAnimatingFrames++
            }
        }
    }
    Connections {
        target: dragFrames.active ? surface.Window.window : null
        function onFrameSwapped() { dragFrames.frame() }
    }
    Connections {
        target: dragFrames.active ? surface : null
        function onLocalWindowsChanged() { dragFrames.change("windows") }
        function onHoveredTileChanged() { dragFrames.change("hover") }
        function onCustomPinRowsChanged() { dragFrames.change("pinRows") }
        function onDashOpenChanged() { dragFrames.change("dash") }
        function onLauncherBackgroundColorChanged() { dragFrames.change("background") }
    }
    Timer {
        id: settle
        onTriggered: {
            dragFrames.active=false
            console.info("UNITYQT_LAUNCHER_DRAG_FRAMES "+JSON.stringify({output:String(surface.Screen.name||""),
                frames:dragFrames.frames,maxIntervalMs:dragFrames.maxInterval,
                elapsedMs:Date.now()-dragFrames.started,settledFrames:dragFrames.settledFrames,
                settledAnimatingFrames:dragFrames.settledAnimatingFrames,animatingTiles:surface.animatingTiles(),
                settledOtherChanges:dragFrames.otherChanges,longDuration:surface.reorderDuration}))
        }
    }
    onPinDropRequested: (id,index) => {
        if (unityNativeActions && unityApplications) unityApplications.movePinTo(id,index)
    }
    onPinMoveRequested: (id,delta) => {
        if (unityNativeActions && unityApplications) unityApplications.movePin(id,delta)
    }
    // KWin's desktop active on this launcher's output (per-output desktops), else
    // KWin's active desktop. Empty when KWin offers no virtual desktop state,
    // which leaves the launcher unfiltered.
    readonly property string currentDesktop: {
        const outputs=unityWindowBackend.outputDesktops || {}
        const name=surface.Screen.name
        return String((name && outputs[name]) || unityWindowBackend.activeDesktop || "")
    }
    // KWin's rule: on_all_desktops, or no desktop membership, means every desktop.
    function onCurrentDesktop(row) {
        const desktops=row.desktops || []
        return !currentDesktop || row.onAllDesktops || desktops.length===0 ||
            desktops.indexOf(currentDesktop)>=0
    }
    readonly property var localWindows: {
        const result=[]
        const sx=surface.Screen.virtualX, sy=surface.Screen.virtualY
        const sw=surface.Screen.width, sh=surface.Screen.height
        for (const row of unityWindowBackend.entries) {
            // Running indicators, counts, grouping and spread use only the windows
            // of the current virtual desktop; pinned tiles stay regardless.
            if (!onCurrentDesktop(row)) continue
            const g=row.geometry
            const x=g.x+g.width/2, y=g.y+g.height/2
            if (x>=sx && x<sx+sw && y>=sy && y<sy+sh) {
                // Filter first, then associate with current pinned applications.
                const id=identityForApp(row.appId)
                const app=unityApplications && id ? unityApplications.catalog.find(e=>e.identity===id) : null
                const useCatalog=app && app.iconValid && !(row.iconQuality>0)
                result.push(unityNativeActions ? Object.assign({},row,{
                    pin:pinnedIds.indexOf(id)>=0 ? id : "",
                    icon:useCatalog ? app.icon : row.icon,
                    iconQuality:useCatalog ? 1 : row.iconQuality
                }) : row)
            }
        }
        return result
    }
    // One evidence line per settled change of the indicators this launcher shows
    // (journal on the host, shell log in nested runs). Window identities only.
    function desktopEvidence() {
        const groups={}
        for (const row of localWindows) {
            const id=row.pin ? "pin:"+row.pin :
                row.appId ? "app:"+String(row.appId).toLowerCase().replace(/\.desktop$/,"") : "window:"+row.key
            groups[id]=(groups[id]||0)+1
        }
        return JSON.stringify({output:String(surface.Screen.name||""),desktop:currentDesktop,
            windows:localWindows.length,groups:groups})
    }
    property string loggedDesktopEvidence: ""
    function logDesktopEvidence() {
        const evidence=desktopEvidence()
        if (evidence===loggedDesktopEvidence) return
        loggedDesktopEvidence=evidence
        console.info("UNITYQT_LAUNCHER_DESKTOP "+evidence)
    }
    onLocalWindowsChanged: Qt.callLater(logDesktopEvidence)
    onCurrentDesktopChanged: {
        // A desktop switch invalidates an open quicklist's window rows.
        closeQuicklist()
        Qt.callLater(logDesktopEvidence)
    }
    function fixtureRow() {
        for (const row of localWindows)
            if (row.caption==="UnityQt Reload Fixture") return row
        return null
    }

    entries: localWindows
    availablePins: pinnedIds
    onPinLaunchRequested: id => {
        if (unityNativeActions && unityApplications && pinnedIds.indexOf(id)>=0)
            unityApplications.launch(id)
    }
    onDashRequested: {
        if (!unityDashWindow) return
        if (unityDashWindow.visible) unityDashWindow.hide()
        else unityDashWindow.show()
    }
    onTaskRequested: key => {
        const row=localWindows.find(e=>e.key===key)
        if (row) unityWindowBackend.request(key,row.active && !row.minimized && row.minimizable ? "minimize" : "activate")
    }
    onWindowSelected: key => unityWindowBackend.request(key,"activate")
    onWindowCloseRequested: key => unityWindowBackend.request(key,"close")
    function taskEvidence() {
        const row=fixtureRow()
        return JSON.stringify({present:!!row,active:!!row && row.active,
            minimized:!!row && row.minimized,count:localWindows.length})
    }
    function fixtureAction(action) {
        const row=fixtureRow()
        return !!row && (action==="activate" || action==="close") && unityWindowBackend.request(row.key,action)
    }
}
