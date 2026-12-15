import QtQuick
import QtQuick.Window

PanelSurface {
    id: surface
    useSystemFonts: true
    liveIndicators: true
    sessionEnabled: false
    titleText: tracker.activeTitle
    controlsAvailable: tracker.activeMaximized
    canClose: tracker.canClose
    canMinimize: tracker.canMinimize
    canRestore: tracker.canRestore
    onControlRequested: action => tracker.requestControl(action)
    ActiveWindowTracker {
        id: tracker
        outputGeometry: Qt.rect(surface.Screen.virtualX,surface.Screen.virtualY,
                                surface.Screen.width,surface.Screen.height)
    }
    function taskEvidence() {
        const row=tracker.taskByCaption("UnityQt Reload Fixture")
        return JSON.stringify({present:row!==null,active:row!==null && row.selected,
            maximized:row!==null && row.maximized,minimized:row!==null && row.minimized,
            title:surface.titleText,controls:surface.controlsAvailable})
    }
    function fixtureAction(action) {
        const row=tracker.activeTask()
        return row!==null && row.caption==="UnityQt Reload Fixture" && tracker.requestControl(action)
    }
}
