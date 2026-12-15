import QtQuick

Rectangle {
    color: "#30242d"
    readonly property bool wallpaperReady: wallpaper.status === Image.Ready
    Image {
        id: wallpaper
        anchors.fill: parent
        source: unityWallpaper
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        smooth: true
    }
}
