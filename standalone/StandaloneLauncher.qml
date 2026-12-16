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
    onWorkspacesRequested: y => {
        if (workspaceEnabled && unityWorkspaceMenu) unityWorkspaceMenu.openAt(y)
    }
    trashEnabled: unityNativeActions
    onTrashRequested: if (unityNativeActions && unityApplications) unityApplications.openTrash()
    onPinChangeRequested: (id,pinned) => {
        if (unityNativeActions && unityApplications) unityApplications.setPinned(id,pinned)
    }
    onPinDropRequested: (id,index) => {
        if (unityNativeActions && unityApplications) unityApplications.movePinTo(id,index)
    }
    onPinMoveRequested: (id,delta) => {
        if (unityNativeActions && unityApplications) unityApplications.movePin(id,delta)
    }
    readonly property var localWindows: {
        const result=[]
        const sx=surface.Screen.virtualX, sy=surface.Screen.virtualY
        const sw=surface.Screen.width, sh=surface.Screen.height
        for (const row of unityWindowBackend.entries) {
            const g=row.geometry
            const x=g.x+g.width/2, y=g.y+g.height/2
            if (x>=sx && x<sx+sw && y>=sy && y<sy+sh) {
                // Filter first, then associate with current pinned applications.
                const id=identityForApp(row.appId)
                result.push(unityNativeActions ? Object.assign({},row,{pin:pinnedIds.indexOf(id)>=0 ? id : ""}) : row)
            }
        }
        return result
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
