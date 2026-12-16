import QtQuick
import QtQuick.Window

LauncherSurface {
    id: surface
    liveMode: true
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
    function pinForApp(id) {
        const name=normalizeIdentity(id)
        for (const pin of Object.keys(defaultPinAliases))
            if (defaultPinAliases[pin].indexOf(name)>=0) return pin
        return ""
    }
    readonly property var resolvedPins: {
        const result={}
        if (!unityNativeActions || !unityApplications) return result
        for (const pin of Object.keys(defaultPinAliases)) {
            for (const alias of defaultPinAliases[pin]) {
                const row=unityApplications.catalog.find(e=>normalizeIdentity(e.identity)===alias)
                if (row) { result[pin]=row.identity; break }
            }
        }
        return result
    }
    Component.onCompleted: if (unityNativeActions)
        console.info("UNITYQT_LAUNCHER_DEFAULT_PINS", JSON.stringify(resolvedPins))
    readonly property var localWindows: {
        const result=[]
        const sx=surface.Screen.virtualX, sy=surface.Screen.virtualY
        const sw=surface.Screen.width, sh=surface.Screen.height
        for (const row of unityWindowBackend.entries) {
            const g=row.geometry
            const x=g.x+g.width/2, y=g.y+g.height/2
            if (x>=sx && x<sx+sw && y>=sy && y<sy+sh) {
                // Filter first, then associate with the fixed pinned shortcuts.
                result.push(unityNativeActions ? Object.assign({},row,{pin:pinForApp(row.appId)}) : row)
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
    availablePins: Object.keys(resolvedPins)
    onPinLaunchRequested: id => {
        const entry=resolvedPins[id]
        if (unityNativeActions && unityApplications && entry)
            unityApplications.launch(entry)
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
