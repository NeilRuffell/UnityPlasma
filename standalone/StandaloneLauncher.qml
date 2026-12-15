import QtQuick
import QtQuick.Window

LauncherSurface {
    id: surface
    liveMode: true
    entries: tracker.entries
    availablePins: tracker.availablePins
    onPinLaunchRequested: id => tracker.launchPin(id)
    onTaskRequested: key => tracker.activateOrMinimize(key)
    onWindowSelected: key => tracker.selectWindow(key)
    onWindowCloseRequested: key => tracker.closeWindow(key)
    LauncherTaskTracker {
        id: tracker
        outputGeometry: Qt.rect(surface.Screen.virtualX,surface.Screen.virtualY,
                                surface.Screen.width,surface.Screen.height)
    }
    function taskEvidence() {
        const row=tracker.entries.find(e=>e.caption==="UnityQt Reload Fixture")
        return JSON.stringify({present:row!==undefined,active:row!==undefined && row.active,
            minimized:row!==undefined && row.minimized, count:tracker.entries.length})
    }
    function fixtureAction(action) {
        const row=tracker.entries.find(e=>e.caption==="UnityQt Reload Fixture")
        if (!row) return false
        if (action==="activate") return tracker.selectWindow(row.key)
        if (action==="close") return tracker.closeWindow(row.key)
        return false
    }
}
