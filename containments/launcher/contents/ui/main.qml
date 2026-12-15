import QtQuick
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore

ContainmentItem {
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    LauncherTaskTracker {
        id: tracker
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
    }
    // Launcher qualification hook
    // Task qualification hook
    // Pin qualification hook
    // Group qualification hook
}
