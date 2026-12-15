import QtQuick
import QtQuick.Window
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore

ContainmentItem {
    id: panel
    // A single explicitly configured stock global-menu child is supported.
    property var menuApplet: null
    property Item menuItem: null
    property Item trayItem: null
    function attachTray() {
        var found=null
        var widgets=Plasmoid.applets
        for (var i=0;i<widgets.length;++i) {
            if (widgets[i].pluginName==="org.kde.plasma.systemtray") { found=widgets[i]; break }
        }
        if (!found) { trayItem=null; return }
        var item=panel.itemFor(found)
        if (!item) return
        if (item !== trayItem || item.parent !== surface.traySlot) {
            trayItem=item
            item.parent=surface.traySlot
            item.anchors.fill=surface.traySlot
            console.info("UNITY_TRAY_ATTACHED")
        }
    }
    property bool forceMenu: false
    readonly property bool menuAvailable: menuApplet !== null && menuItem !== null &&
        (menuApplet.status === PlasmaCore.Types.ActiveStatus ||
         menuApplet.status === PlasmaCore.Types.NeedsAttentionStatus ||
         menuApplet.status === PlasmaCore.Types.AcceptingInputStatus)
    readonly property bool menuEngaged: menuApplet !== null &&
        (menuApplet.status === PlasmaCore.Types.NeedsAttentionStatus ||
         menuApplet.status === PlasmaCore.Types.AcceptingInputStatus)
    HoverHandler { id: panelPointer }
    function attachMenu() {
        var found=null
        var widgets=Plasmoid.applets
        for (var i=0; i<widgets.length; ++i) {
            if (widgets[i].pluginName==="org.kde.plasma.appmenu") { found=widgets[i]; break }
        }
        if (!found) {
            menuApplet=null
            menuItem=null
            return
        }
        var item=panel.itemFor(found)
        if (!item) return
        if (item !== menuItem || item.parent !== surface.menuSlot) {
            menuApplet=found
            menuItem=item
            item.parent=surface.menuSlot
            item.anchors.fill=surface.menuSlot
            console.info("UNITY_APPMENU_ATTACHED")
        }
    }
    // itemFor can initially be null while the native child completes.
    Timer {
        interval: 250
        running: true
        repeat: true
        onTriggered: { panel.attachMenu(); panel.attachTray() }
    }
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    ActiveWindowTracker {
        id: windowTracker
        outputGeometry: Qt.rect(surface.Screen.virtualX,surface.Screen.virtualY,
                                surface.Screen.width,surface.Screen.height)
    }
    PanelSurface {
        id: surface
        useSystemFonts: true
        anchors.fill: parent
        titleText: windowTracker.activeTitle
        liveIndicators: true
        trayAttached: panel.trayItem !== null
        sessionEnabled: true
        externalHover: panelPointer.hovered || panel.menuEngaged
        menuVisible: panel.menuAvailable && windowTracker.hasActiveWindow &&
            (panelPointer.hovered || panel.forceMenu || panel.menuEngaged)
        controlsAvailable: windowTracker.activeMaximized
        canClose: windowTracker.canClose
        canMinimize: windowTracker.canMinimize
        canRestore: windowTracker.canRestore
        onControlRequested: action => windowTracker.requestControl(action)
    }
    // Native qualification hook
    // Window qualification hook
    // Control qualification hook
    // Menu qualification hook
    // Indicator qualification hook
    // Session qualification hook
    // Output qualification hook
}
