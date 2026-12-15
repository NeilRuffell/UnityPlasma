import QtQuick
import QtQuick.Window
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore

ContainmentItem {
    id: launcher
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    LauncherTaskTracker {
        id: tracker
        outputGeometry: Qt.rect(surface.Screen.virtualX,surface.Screen.virtualY,
                                surface.Screen.width,surface.Screen.height)
        // Pin configuration qualification hook
    }
    LauncherSurface {
        id: surface
        anchors.fill: parent
        liveMode: true
        entries: tracker.entries
        availablePins: tracker.availablePins
        onPinLaunchRequested: id => tracker.launchPin(id)
        onTaskRequested: key => tracker.activateOrMinimize(key)
        onWindowSelected: key => tracker.selectWindow(key)
        onWindowCloseRequested: key => tracker.closeWindow(key)
        onDashRequested: {
            if (dash.visible) dash.close()
            else dash.openDash()
        }
    }
    DashSurface {
        id: dash
        parent: surface
        appletInterface: launcher
    }
    // Launcher qualification hook
    // Task qualification hook
    // Pin qualification hook
    // Group qualification hook
    // Dash qualification hook
    // Output qualification hook
}
