import QtQuick
import QtQuick.Window

LauncherSurface {
    id: surface
    liveMode: true
    readonly property var localWindows: {
        const result=[]
        const sx=surface.Screen.virtualX, sy=surface.Screen.virtualY
        const sw=surface.Screen.width, sh=surface.Screen.height
        for (const row of unityWindowBackend.entries) {
            const g=row.geometry
            const x=g.x+g.width/2, y=g.y+g.height/2
            if (x>=sx && x<sx+sw && y>=sy && y<sy+sh) result.push(row)
        }
        return result
    }
    function fixtureRow() {
        for (const row of localWindows)
            if (row.caption==="UnityQt Reload Fixture") return row
        return null
    }

    entries: localWindows
    // Application launching is a separate gate; do not dispatch host apps.
    availablePins: []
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
