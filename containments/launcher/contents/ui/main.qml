import QtQuick
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore

ContainmentItem {
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    LauncherSurface { anchors.fill: parent }
}
