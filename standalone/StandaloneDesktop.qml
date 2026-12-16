import QtQuick
import QtQuick.Controls

Rectangle {
    id: desktop
    color: "#30242d"
    readonly property var files: unityDesktopFiles
    readonly property int desktopIconSize: files ? files.iconSize : 64
    readonly property int cellWidth: Math.max(desktopIconSize + 44, Math.ceil(desktopFont.averageCharacterWidth * 15))
    readonly property int cellHeight: desktopIconSize + Math.ceil(desktopFont.height * 2) + 28
    readonly property int iconRows: Math.max(1, Math.floor((height - 24) / cellHeight))
    property bool singleClickActivation: Qt.styleHints.singleClickActivation
    FontMetrics { id: desktopFont; font: Qt.application.font }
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
        property string typeAhead: ""
        Timer { id: typeAheadReset; interval: 950; onTriggered: icons.typeAhead="" }
        Connections {
            target: desktop.files
            function onSelectionChanged() {
                if (!desktop.files || !desktop.files.current) return
                const entry=desktop.files.entries.find(row => row.path===desktop.files.current)
                if (!entry) return
                const y=Math.floor(entry.slot/desktop.iconColumns)*desktop.cellHeight
                if (y < icons.contentY) icons.contentY=y
                else if (y+desktop.cellHeight > icons.contentY+icons.height)
                    icons.contentY=Math.min(icons.contentHeight-icons.height,y+desktop.cellHeight-icons.height)
            }
        }
        Keys.onPressed: event => {
            if (!desktop.files) return
            const ctrl = event.modifiers & Qt.ControlModifier
            const shift = event.modifiers & Qt.ShiftModifier
            if (event.key===Qt.Key_Menu || (shift && event.key===Qt.Key_F10)) desktop.files.keyboardMenu()
            else if ((event.modifiers & Qt.AltModifier) && (event.key===Qt.Key_Return || event.key===Qt.Key_Enter)) desktop.files.properties()
            else if (ctrl && event.key===Qt.Key_D) desktop.files.duplicate()
            else if (ctrl && event.key===Qt.Key_Z) desktop.files.undo()
            else if (ctrl && event.key===Qt.Key_H) desktop.files.setShowHidden(!desktop.files.showHidden)
            else if (event.key===Qt.Key_F5) desktop.files.refreshView()
            else if (ctrl && event.key === Qt.Key_A) desktop.files.selectAll()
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
            else if (event.key === Qt.Key_Up) desktop.files.navigate(-2, !!shift)
            else if (event.key === Qt.Key_Down) desktop.files.navigate(2, !!shift)
            else if (!ctrl && !(event.modifiers & Qt.AltModifier) && event.text && event.text.trim().length > 0) {
                icons.typeAhead += event.text
                typeAheadReset.restart()
                desktop.files.selectByName(icons.typeAhead)
            } else return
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
                desktop.files.beginBand(extending)
            }
            onPositionChanged: event => {
                if (!(pressedButtons & Qt.LeftButton)) return
                band.x = Math.min(startX,event.x); band.y = Math.min(startY,event.y)
                band.width = Math.abs(startX-event.x); band.height = Math.abs(startY-event.y)
                band.visible = band.width > 3 || band.height > 3
                if (band.visible) desktop.files.updateBand(Math.floor(band.x/desktop.cellWidth),
                    Math.floor(band.y/desktop.cellHeight),
                    Math.floor((band.x+band.width)/desktop.cellWidth),
                    Math.floor((band.y+band.height)/desktop.cellHeight), desktop.iconColumns)
            }
            onReleased: { desktop.files.endBand(); band.visible = false }
            onCanceled: { desktop.files.endBand(); band.visible = false }
        }
        Repeater {
            model: desktop.files ? desktop.files.entryModel : null
            delegate: Item {
                id: tile
                required property var entry
                readonly property bool selected: desktop.files.selection.indexOf(entry.path) >= 0
                readonly property bool current: desktop.files.current === entry.path
                readonly property bool cut: desktop.files.cutPaths.indexOf(entry.path) >= 0
                x: (entry.slot % desktop.iconColumns) * desktop.cellWidth
                y: Math.floor(entry.slot / desktop.iconColumns) * desktop.cellHeight
                width: desktop.cellWidth
                height: desktop.cellHeight
                Accessible.role: Accessible.ListItem
                Accessible.name: entry.name
                Accessible.description: entry.type
                // Native ItemDelegate handles hover/selection/focus appearance;
                // a transparent desktop label avoids an opaque rectangle on
                // every icon. Palette comes exclusively from the native style.
                ItemDelegate {
                    id: nativeTile
                    anchors.fill: parent
                    anchors.margins: 5
                    highlighted: tile.selected
                    Binding { target: nativeTile.background; property: "visible"; value: tile.selected || hit.containsMouse }
                    hoverEnabled: true
                    text: tile.entry.name
                    padding: 3
                    focusPolicy: Qt.NoFocus
                    contentItem: Item {
                        Image {
                            id: fileIcon
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: 2
                            width: desktop.desktopIconSize
                            height: width
                            sourceSize: Qt.size(Math.ceil(desktop.desktopIconSize * Screen.devicePixelRatio), Math.ceil(desktop.desktopIconSize * Screen.devicePixelRatio))
                            source: "image://desktopicon/" + tile.entry.icon
                            fillMode: Image.PreserveAspectFit
                            opacity: tile.cut || tile.entry.hidden ? 0.48 : 1
                        }
                        Text {
                            id: filename
                            objectName: "desktopFilename"
                            font: Qt.application.font
                            anchors.left: parent.left; anchors.right: parent.right
                            anchors.top: fileIcon.bottom
                            anchors.topMargin: 4
                            text: tile.entry.name
                            textFormat: Text.PlainText
                            // Sample the cropped wallpaper behind each label, not
                            // the unrelated application palette. Keep glyphs solid.
                            readonly property bool lightBackdrop: {
                                if (wallpaper.status!==Image.Ready || wallpaper.paintedWidth<=0 || wallpaper.paintedHeight<=0)
                                    return false
                                const px=icons.x+tile.x+nativeTile.x+nativeTile.padding+x
                                const py=icons.y+tile.y-icons.contentY+nativeTile.y+nativeTile.padding+y
                                return desktop.files.lightWallpaperRegion(wallpaper.source,
                                    Qt.rect((px+(wallpaper.paintedWidth-wallpaper.width)/2)/wallpaper.paintedWidth,
                                            (py+(wallpaper.paintedHeight-wallpaper.height)/2)/wallpaper.paintedHeight,
                                            width/wallpaper.paintedWidth,height/wallpaper.paintedHeight))
                            }
                            color: tile.selected ? colors.highlightedText : lightBackdrop ? "black" : "white"
                            style: tile.selected ? Text.Normal : Text.Raised
                            styleColor: lightBackdrop ? Qt.rgba(1,1,1,0.65) : Qt.rgba(0,0,0,0.65)
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignTop
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }
                    }
                    ToolTip.visible: hit.containsMouse && !hit.pressed && !hit.dragged
                    ToolTip.delay: 750
                    ToolTip.text: tile.entry.fileName + "\n" + tile.entry.type
                    MouseArea {
                        id: hit
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: desktop.singleClickActivation ? Qt.PointingHandCursor : Qt.ArrowCursor
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        property real pressX
                        property real pressY
                        property bool dragged: false
                        onPressed: event => {
                            icons.forceActiveFocus()
                            pressX=event.x; pressY=event.y; dragged=false
                            if (event.button === Qt.RightButton) {
                                let p=mapToItem(desktop,event.x,event.y)
                                desktop.files.menu(Math.round(p.x),Math.round(p.y),tile.entry.path)
                            } else if (!tile.selected || event.modifiers)
                                desktop.files.select(tile.entry.path,event.modifiers)
                        }
                        onPositionChanged: event => {
                            if (!dragged && (pressedButtons & Qt.LeftButton) &&
                                Math.hypot(event.x-pressX,event.y-pressY) >= Qt.styleHints.startDragDistance) {
                                dragged=true
                                desktop.files.startDrag(tile.entry.path)
                            }
                        }
                        onClicked: event => {
                            if (event.button===Qt.LeftButton && !dragged && !event.modifiers) {
                                desktop.files.select(tile.entry.path,0)
                                if (desktop.singleClickActivation) desktop.files.open()
                            }
                        }
                        onDoubleClicked: event => {
                            if (event.button===Qt.LeftButton && !desktop.singleClickActivation && !event.modifiers)
                                desktop.files.open()
                        }
                        onExited: if (!pressed) dragged=false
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
