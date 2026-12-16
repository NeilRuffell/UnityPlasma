import QtQuick

Rectangle {
    color: "#30242d"
    readonly property bool wallpaperReady: unityWallpaperController
        ? (wallpaper.status === Image.Ready || wallpaper.status === Image.Null || wallpaper.status === Image.Error)
        : wallpaper.status === Image.Ready
    Image {
        id: wallpaper
        anchors.fill: parent
        source: unityWallpaperController ? unityWallpaperController.wallpaper : unityWallpaper
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        smooth: true
        onStatusChanged: {
            if (!unityWallpaperController) return
            if (status === Image.Ready) console.info("UNITYQT_WALLPAPER_READY")
            if (status === Image.Error) console.warn("UNITYQT_WALLPAPER_LOAD_FAILED")
        }
    }
    MouseArea {
        anchors.fill: parent
        enabled: !!unityWallpaperMenu
        acceptedButtons: Qt.RightButton
        onClicked: event => unityWallpaperMenu.openAt(Math.round(event.x),Math.round(event.y))
    }
}
