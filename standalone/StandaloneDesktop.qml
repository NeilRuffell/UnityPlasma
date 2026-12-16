import QtQuick
import QtQuick.Controls

Rectangle {
    id: desktop
    color: "#30242d"
    readonly property var files: unityDesktopFiles
    readonly property int cellWidth: 104
    readonly property int cellHeight: 100
    readonly property int iconColumns: Math.max(1, Math.floor((width - 64) / cellWidth))
    readonly property real iconScroll: icons.contentY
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
        enabled: !desktop.files && !!unityWallpaperMenu
        acceptedButtons: Qt.RightButton
        onClicked: event => unityWallpaperMenu.openAt(Math.round(event.x),Math.round(event.y))
    }
    SystemPalette { id: colors }

    Flickable {
        id: icons
        visible: !!desktop.files
        anchors.left: parent.left
        anchors.leftMargin: 64
        anchors.top: parent.top
        anchors.topMargin: 24
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        clip: true
        contentWidth: width
        contentHeight: Math.max(height, desktop.files ? Math.ceil((desktop.files.lastSlot+1)/desktop.iconColumns)*desktop.cellHeight : 0)
        interactive: false
        focus: visible
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        WheelHandler {
            onWheel: event => {
                icons.contentY = Math.max(0, Math.min(icons.contentHeight-icons.height,
                                                      icons.contentY-event.angleDelta.y/2))
                event.accepted = true
            }
        }
        Keys.onPressed: event => {
            if (!desktop.files) return
            const ctrl = event.modifiers & Qt.ControlModifier
            const shift = event.modifiers & Qt.ShiftModifier
            if (ctrl && event.key === Qt.Key_A) desktop.files.selectAll()
            else if (ctrl && event.key === Qt.Key_C) desktop.files.cutOrCopy(false)
            else if (ctrl && event.key === Qt.Key_X) desktop.files.cutOrCopy(true)
            else if (ctrl && event.key === Qt.Key_V) desktop.files.paste()
            else if (ctrl && shift && event.key === Qt.Key_N) desktop.files.createFolder()
            else if (event.key === Qt.Key_F2) desktop.files.rename()
            else if (event.key === Qt.Key_Delete && !shift) desktop.files.trash()
            else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) desktop.files.open()
            else if (event.key === Qt.Key_Escape) desktop.files.clearSelection()
            else if (event.key === Qt.Key_Left) desktop.files.navigate(-1, !!shift)
            else if (event.key === Qt.Key_Right) desktop.files.navigate(1, !!shift)
            else if (event.key === Qt.Key_Up) desktop.files.navigate(-desktop.iconColumns, !!shift)
            else if (event.key === Qt.Key_Down) desktop.files.navigate(desktop.iconColumns, !!shift)
            else return
            event.accepted = true
        }

        MouseArea {
            id: emptyArea
            width: icons.contentWidth
            height: icons.contentHeight
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            property real startX: 0
            property real startY: 0
            property bool extending: false
            onPressed: event => {
                icons.forceActiveFocus()
                if (event.button === Qt.RightButton) {
                    let p = mapToItem(desktop, event.x, event.y)
                    desktop.files.menu(Math.round(p.x), Math.round(p.y), "")
                    return
                }
                startX = event.x; startY = event.y
                extending = !!(event.modifiers & Qt.ControlModifier)
                if (!extending) desktop.files.clearSelection()
            }
            onPositionChanged: event => {
                if (!(pressedButtons & Qt.LeftButton)) return
                band.x = Math.min(startX,event.x); band.y = Math.min(startY,event.y)
                band.width = Math.abs(startX-event.x); band.height = Math.abs(startY-event.y)
                band.visible = band.width > 3 || band.height > 3
            }
            onReleased: event => {
                if (band.visible) {
                    desktop.files.selectSlots(Math.floor(band.x/desktop.cellWidth),
                        Math.floor(band.y/desktop.cellHeight),
                        Math.floor((band.x+band.width)/desktop.cellWidth),
                        Math.floor((band.y+band.height)/desktop.cellHeight),
                        desktop.iconColumns, extending)
                }
                band.visible = false
            }
            onCanceled: band.visible = false
        }
        Repeater {
            model: desktop.files ? desktop.files.entries : []
            delegate: Item {
                id: tile
                required property var modelData
                readonly property bool selected: desktop.files.selection.indexOf(modelData.path) >= 0
                x: (modelData.slot % desktop.iconColumns) * desktop.cellWidth
                y: Math.floor(modelData.slot / desktop.iconColumns) * desktop.cellHeight
                width: desktop.cellWidth
                height: desktop.cellHeight
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 3
                    radius: 3
                    color: colors.highlight
                    opacity: tile.selected ? 0.8 : 0
                }
                Image {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 6
                    width: 48; height: 48
                    sourceSize.width: 96; sourceSize.height: 96
                    source: "image://desktopicon/" + tile.modelData.icon
                    fillMode: Image.PreserveAspectFit
                }
                Label {
                    anchors.left: parent.left; anchors.right: parent.right
                    anchors.margins: 5
                    y: 58
                    height: 38
                    text: tile.modelData.name
                    textFormat: Text.PlainText
                    color: tile.selected ? colors.highlightedText : colors.windowText
                    background: Rectangle {
                        color: colors.window
                        opacity: tile.selected ? 0 : 0.85
                        radius: 2
                    }
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignTop
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    property real pressX
                    property real pressY
                    property bool dragged: false
                    onPressed: event => {
                        icons.forceActiveFocus()
                        pressX=event.x; pressY=event.y; dragged=false
                        if (event.button === Qt.RightButton) {
                            let p=mapToItem(desktop,event.x,event.y)
                            desktop.files.menu(Math.round(p.x),Math.round(p.y),tile.modelData.path)
                        } else if (!tile.selected || event.modifiers)
                            desktop.files.select(tile.modelData.path,event.modifiers)
                    }
                    onPositionChanged: event => {
                        if (!dragged && pressedButtons & Qt.LeftButton &&
                            Math.hypot(event.x-pressX,event.y-pressY) >= Qt.styleHints.startDragDistance) {
                            dragged=true
                            desktop.files.startDrag(tile.modelData.path)
                        }
                    }
                    onClicked: event => {
                        if (event.button===Qt.LeftButton && !dragged && !event.modifiers)
                            desktop.files.select(tile.modelData.path,0)
                    }
                    onDoubleClicked: event => {
                        if (event.button===Qt.LeftButton) desktop.files.open()
                    }
                }
            }
        }
        Rectangle {
            id: band
            visible: false
            color: Qt.rgba(colors.highlight.r,colors.highlight.g,colors.highlight.b,0.25)
            border.color: colors.highlight
            z: 2
        }
    }
}
