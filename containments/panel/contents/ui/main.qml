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
        controlsAvailable: windowTracker.activeMaximized
        canClose: windowTracker.canClose
        canMinimize: windowTracker.canMinimize
        canRestore: windowTracker.canRestore
        onControlRequested: action => windowTracker.requestControl(action)
    }
    // Native qualification hook
    // Window qualification hook
    // Control qualification hook
}
