import QtQuick
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore

ContainmentItem {
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    LauncherTaskTracker { id: tracker }
    LauncherSurface {
        id: surface
        anchors.fill: parent
        liveMode: true
        entries: tracker.entries
        onTaskRequested: key => tracker.activateOrMinimize(key)
    }
    // Launcher qualification hook
    // Task qualification hook
}
