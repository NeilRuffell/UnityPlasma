import QtQuick
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore

ContainmentItem {
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    ActiveWindowTracker { id: windowTracker }
    PanelSurface {
        id: surface
        anchors.fill: parent
        titleText: windowTracker.activeTitle
    }
    // Native qualification hook
    // Window qualification hook
}
