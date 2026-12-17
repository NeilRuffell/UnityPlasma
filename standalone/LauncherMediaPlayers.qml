// Plasma's own MPRIS model (plasma-workspace libkmpris), exactly as the Plasma
// task manager's ContextMenu.qml uses it. Loaded through a Loader so that the
// launcher keeps working, without media controls, where the module is absent.
import QtQuick
import org.kde.plasma.private.mpris as Mpris

QtObject {
    readonly property Mpris.Mpris2Model model: Mpris.Mpris2Model {}
    // Mpris2Model::playerForLauncherUrl: PID first, then the MPRIS DesktopEntry.
    function playerFor(desktopId, pid) {
        return model.playerForLauncherUrl("applications:" + desktopId, pid)
    }
}
