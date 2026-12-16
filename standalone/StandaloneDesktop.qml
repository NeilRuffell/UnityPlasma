import QtQuick
import QtQuick.Controls

Rectangle {
    id: desktop
    color: "#30242d"
    readonly property var files: unityDesktopFiles
    // These are the same logical reservations as the standalone panel and
    // launcher layer surfaces. The desktop window tracks the current output.
    readonly property int usableLeft: 64
    readonly property int usableTop: 24
    readonly property int usableWidth: Math.max(0, width-usableLeft)
    readonly property int usableHeight: Math.max(0, height-usableTop)
    readonly property int preferredIconSize: files ? files.iconSize : 64
    readonly property int labelAllowance: Math.ceil(desktopFont.height*2)+28
    readonly property int naturalIconSize: Math.max(1, Math.min(preferredIconSize,
        usableWidth-16, usableHeight-labelAllowance))
    readonly property int cellWidth: Math.max(1, Math.min(usableWidth,
        Math.max(naturalIconSize+44,Math.ceil(desktopFont.averageCharacterWidth*15))))
    readonly property int desktopIconSize: Math.max(1,Math.min(naturalIconSize,usableHeight-footerHeight-labelAllowance))
    readonly property int cellHeight: desktopIconSize+labelAllowance
    readonly property int iconColumns: Math.max(1,Math.floor(usableWidth/cellWidth))
    readonly property int count: files ? files.entries.length : 0
    readonly property int naturalRows: Math.max(1,Math.floor(usableHeight/(naturalIconSize+labelAllowance)))
    readonly property bool overflow: count>naturalRows*iconColumns
    readonly property int footerHeight: overflow ? Math.ceil(pageControls.implicitHeight)+4 : 0
    readonly property int iconRows: Math.max(1,Math.floor((usableHeight-footerHeight)/cellHeight))
    readonly property int pageCapacity: iconColumns*iconRows
    readonly property int pageCount: Math.max(1,Math.ceil(count/pageCapacity))
    property int currentPage: 0
    readonly property int iconScroll: currentPage*iconRows*cellHeight
    property bool singleClickActivation: Qt.styleHints.singleClickActivation
    FontMetrics { id: desktopFont; font: Qt.application.font }
    function synchronizeGrid() {
        if (!files || usableWidth<=0 || usableHeight<=0) return
        files.setGrid(iconColumns,iconRows)
        currentPage=Math.max(0,Math.min(currentPage,pageCount-1))
    }
    onIconColumnsChanged: Qt.callLater(synchronizeGrid)
    onIconRowsChanged: Qt.callLater(synchronizeGrid)
    onPageCountChanged: currentPage=Math.max(0,Math.min(currentPage,pageCount-1))
    onCurrentPageChanged: if (icons) icons.cancelRename()
    Component.onCompleted: synchronizeGrid()
    function changePage(page) {
        currentPage=Math.max(0,Math.min(page,pageCount-1))
    }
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

    // The remainder outside full cells is still a conventional blank desktop.
    MouseArea {
        x: desktop.usableLeft; y: desktop.usableTop
        width: desktop.usableWidth; height: desktop.usableHeight
        enabled: !!desktop.files
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: event => {
            icons.cancelRename()
            icons.forceActiveFocus()
            if (event.button===Qt.RightButton) {
                const p=mapToItem(desktop,event.x,event.y)
                desktop.files.menu(Math.round(p.x),Math.round(p.y),"")
            } else desktop.files.clearSelection()
        }
    }
    Item {
        id: icons
        objectName: "desktopGrid"
        visible: !!desktop.files
        x: desktop.usableLeft; y: desktop.usableTop
        width: desktop.usableWidth
        height: desktop.iconRows*desktop.cellHeight
        clip: true
        focus: visible
        WheelHandler {
            enabled: desktop.pageCount>1
            onWheel: event => {
                if (event.angleDelta.y) desktop.changePage(desktop.currentPage+(event.angleDelta.y<0?1:-1))
                event.accepted=true
            }
        }
        property string typeAhead: ""
        property string pendingRename: ""
        property string editingPath: ""
        function cancelRename() {
            renameTimer.stop()
            pendingRename=""
            editingPath=""
        }
        Timer {
            id: renameTimer
            interval: Qt.styleHints.mouseDoubleClickInterval+50
            onTriggered: {
                const path=icons.pendingRename
                icons.pendingRename=""
                if (icons.activeFocus && desktop.files.selection.length===1 &&
                    desktop.files.selection[0]===path)
                    icons.editingPath=path
            }
        }
        Timer { id: typeAheadReset; interval: 950; onTriggered: icons.typeAhead="" }
        Connections {
            target: desktop.files
            function onSelectionChanged() {
                if (!desktop.files) return
                if (desktop.files.selection.length!==1 ||
                    (icons.pendingRename && desktop.files.selection[0]!==icons.pendingRename) ||
                    (icons.editingPath && desktop.files.selection[0]!==icons.editingPath))
                    icons.cancelRename()
                if (!desktop.files.current) return
                const entry=desktop.files.entries.find(row => row.path===desktop.files.current)
                if (entry) desktop.changePage(Math.floor(entry.slot/desktop.pageCapacity))
            }
        }
        Keys.onPressed: event => {
            if (!desktop.files || icons.editingPath) return
            icons.cancelRename()
            const ctrl = event.modifiers & Qt.ControlModifier
            const shift = event.modifiers & Qt.ShiftModifier
            if (event.key===Qt.Key_Menu || (shift && event.key===Qt.Key_F10)) desktop.files.keyboardMenu()
            else if ((event.modifiers & Qt.AltModifier) && (event.key===Qt.Key_Return || event.key===Qt.Key_Enter)) desktop.files.properties()
            else if (ctrl && event.key===Qt.Key_D) desktop.files.duplicate()
            else if (ctrl && event.key===Qt.Key_Z) desktop.files.undo()
            else if (ctrl && event.key===Qt.Key_H) desktop.files.setShowHidden(!desktop.files.showHidden)
            else if (event.key===Qt.Key_PageUp) desktop.changePage(desktop.currentPage-1)
            else if (event.key===Qt.Key_PageDown) desktop.changePage(desktop.currentPage+1)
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
            width: icons.width
            height: icons.height
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            property real startX: 0
            property real startY: 0
            property bool extending: false
            onPressed: event => {
                icons.cancelRename()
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
                    Math.floor(band.y/desktop.cellHeight)+desktop.currentPage*desktop.iconRows,
                    Math.floor((band.x+band.width)/desktop.cellWidth),
                    Math.floor((band.y+band.height)/desktop.cellHeight)+desktop.currentPage*desktop.iconRows, desktop.iconColumns)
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
                y: Math.floor(entry.slot / desktop.iconColumns) * desktop.cellHeight-desktop.iconScroll
                visible: Math.floor(entry.slot/desktop.pageCapacity)===desktop.currentPage
                readonly property bool editing: icons.editingPath===entry.path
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
                    objectName: "desktopTileControl"
                    anchors.fill: parent
                    anchors.margins: 5
                    highlighted: tile.selected && !tile.editing
                    Binding { target: nativeTile.background; property: "visible"; value: !tile.editing && (tile.selected || hit.containsMouse) }
                    hoverEnabled: !tile.editing
                    text: tile.entry.name
                    padding: 3
                    focusPolicy: Qt.NoFocus
                    contentItem: Item {
                        Image {
                            id: fileIcon
                            objectName: "desktopIconImage"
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
                            visible: !tile.editing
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
                                const py=icons.y+tile.y+nativeTile.y+nativeTile.padding+y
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
                        ScrollView {
                            id: renameBox
                            objectName: "desktopRenameBox"
                            visible: tile.editing
                            anchors.left: parent.left; anchors.right: parent.right
                            anchors.top: filename.top
                            anchors.bottom: parent.bottom
                            // Use the platform's normal, unfocused Frame
                            // instead of a single-line input's focus ring.
                            // The base fill and selection follow the palette.
                            padding: 1
                            clip: true
                            contentWidth: availableWidth
                            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                            ScrollBar.vertical.policy: ScrollBar.AsNeeded
                            background: Frame {
                                id: renameFrame
                                objectName: "desktopRenameFrame"
                                padding: 0
                                Rectangle {
                                    parent: renameFrame
                                    anchors.fill: parent
                                    z: -2
                                    color: editor.palette.base
                                }
                            }
                            TextArea {
                                id: editor
                                objectName: "desktopRenameEditor"
                                font: Qt.application.font
                                padding: 2
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignTop
                                wrapMode: TextEdit.Wrap
                                textFormat: TextEdit.PlainText
                                selectByMouse: true
                                background: null
                                onVisibleChanged: if (visible) {
                                    text=tile.entry.fileName
                                    forceActiveFocus()
                                    const dot=text.lastIndexOf(".")
                                    // Keep the start of a long wrapped name
                                    // in view while selecting its entire basename.
                                    select(!tile.entry.folder && dot>0 ? dot : text.length,0)
                                }
                                function commitRename() {
                                    if (desktop.files.renameInline(tile.entry.path,text)) {
                                        icons.cancelRename()
                                        icons.forceActiveFocus()
                                    }
                                }
                                // Consume Return rather than inserting a newline
                                // or bubbling the key into file activation.
                                Keys.priority: Keys.BeforeItem
                                Keys.onReturnPressed: event => { event.accepted=true; commitRename() }
                                Keys.onEnterPressed: event => { event.accepted=true; commitRename() }
                                Keys.onEscapePressed: event => {
                                    event.accepted=true
                                    icons.cancelRename()
                                    icons.forceActiveFocus()
                                }
                                onActiveFocusChanged: if (!activeFocus && visible) icons.cancelRename()
                            }
                        }
                    }
                    ToolTip.visible: !tile.editing && hit.containsMouse && !hit.pressed && !hit.dragged
                    ToolTip.delay: 750
                    ToolTip.text: tile.entry.fileName + "\n" + tile.entry.type
                    MouseArea {
                        id: hit
                        anchors.fill: parent
                        enabled: !tile.editing
                        hoverEnabled: true
                        cursorShape: desktop.singleClickActivation ? Qt.PointingHandCursor : Qt.ArrowCursor
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        property real pressX
                        property real pressY
                        property bool dragged: false
                        property bool renameEligible: false
                        onPressed: event => {
                            icons.cancelRename()
                            icons.forceActiveFocus()
                            pressX=event.x; pressY=event.y; dragged=false
                            const labelPoint=mapToItem(filename,event.x,event.y)
                            renameEligible=event.button===Qt.LeftButton && !event.modifiers &&
                                tile.selected && desktop.files.selection.length===1 &&
                                labelPoint.x>=0 && labelPoint.x<filename.width &&
                                labelPoint.y>=0 && labelPoint.y<filename.height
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
                                renameEligible=false
                                icons.cancelRename()
                                desktop.files.startDrag(tile.entry.path)
                            }
                        }
                        onClicked: event => {
                            if (event.button===Qt.LeftButton && !dragged && !event.modifiers) {
                                desktop.files.select(tile.entry.path,0)
                                if (renameEligible) {
                                    icons.pendingRename=tile.entry.path
                                    renameTimer.restart()
                                } else if (desktop.singleClickActivation) desktop.files.open()
                            }
                        }
                        onDoubleClicked: event => {
                            icons.cancelRename()
                            renameEligible=false
                            if (event.button===Qt.LeftButton && !desktop.singleClickActivation && !event.modifiers)
                                desktop.files.open()
                        }
                        onCanceled: { renameEligible=false; icons.cancelRename() }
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
    Row {
        id: pageControls
        visible: desktop.pageCount>1
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        anchors.margins: 2
        spacing: 4
        Button {
            focusPolicy: Qt.NoFocus
            text: qsTr("Previous")
            enabled: desktop.currentPage>0
            onClicked: desktop.changePage(desktop.currentPage-1)
        }
        Label {
            anchors.verticalCenter: parent.verticalCenter
            text: (desktop.currentPage+1)+" / "+desktop.pageCount
            color: "white"
            style: Text.Raised
            styleColor: "black"
        }
        Button {
            focusPolicy: Qt.NoFocus
            text: qsTr("Next")
            enabled: desktop.currentPage+1<desktop.pageCount
            onClicked: desktop.changePage(desktop.currentPage+1)
        }
    }
}
