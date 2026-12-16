import QtQuick
import QtQuick.Window
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Independent Dash surface; same rendering baseline, standalone catalog.
Item {
    id: dash
    signal dismissRequested()
    function close() { unityDashWindow.hide(); dismissRequested() }
    function roleFont(ratio, heading) {
        const base = Application.font
        if (ratio === 1 && !heading) return base
        const options = {family: base.family, bold: heading || base.bold, italic: base.italic}
        if (base.pointSize > 0) options.pointSize = base.pointSize * ratio
        else options.pixelSize = Math.max(1, Math.round(base.pixelSize * ratio))
        return Qt.font(options)
    }
    readonly property var catalog: unityApplications.catalog
    property alias query: search.text
    property bool fileMode: false
    property bool hudMode: false
    property bool hudHadTarget: false
    readonly property var hudResults: {
        const rows=unityMenuBackend && hudMode ? unityMenuBackend.hudActions : []
        const terms=hudSearch.text.trim().toLowerCase().split(/\s+/).filter(t=>t.length>0)
        return rows.filter(row=>terms.every(t=>row.label.toLowerCase().includes(t))).slice(0,120)
    }
    function openHud() {
        fileMode=false
        hudHadTarget=!!unityMenuBackend && unityMenuBackend.hudActive
        hudSearch.text=""
        hudList.currentIndex=0
        hudSearch.forceActiveFocus()
    }
    function activateHud(row) {
        if (!row || !unityMenuBackend || !hudMode) return
        if (unityMenuBackend.activateHud(row.path,row.label)) close()
    }
    readonly property bool fileQueryMatches: fileMode && unityApplications.fileQuery===query.trim()
    readonly property var results: fileMode
        ? (fileQueryMatches ? unityApplications.fileResults : [])
        : filterCatalog(catalog,query)
    function queueFileSearch() {
        fileDebounce.stop()
        if (unityApplications.nativeLauncher) {
            unityApplications.cancelFileSearch()
            if (fileMode && unityDashWindow.visible && query.trim().length>=2)
                fileDebounce.restart()
        }
    }
    Timer {
        id: fileDebounce
        interval: 275
        onTriggered: if (dash.fileMode && unityDashWindow.visible)
            unityApplications.searchFiles(dash.query)
    }
    onFileModeChanged: {
        queueFileSearch()
        Qt.callLater(dash.selectFirstResult)
    }
    readonly property int appCount: catalog.length
    focus: true
    function openDash() {
        fileMode=false
        query=""
        search.forceActiveFocus()
    }
    Connections {
        target: unityDashWindow
        function onVisibilityChanged() {
            if (unityDashWindow.visible) {
                if (dash.hudMode) dash.openHud()
                else dash.openDash()
            } else {
                if (dash.hudMode && unityMenuBackend) unityMenuBackend.endHud()
                dash.hudMode=false
                dash.hudHadTarget=false
                if (dash.fileMode) dash.queueFileSearch()
            }
        }
    }
    Connections {
        target: unityMenuBackend
        function onChanged() {
            if (dash.hudMode && dash.hudHadTarget && !unityMenuBackend.hudActive && unityDashWindow.visible)
                dash.close()
        }
    }
    Connections {
        target: unityApplications
        function onFileSearchChanged() {
            if (dash.fileQueryMatches && !unityApplications.fileSearchPending)
                Qt.callLater(dash.selectFirstResult)
        }
    }
    Keys.onEscapePressed: close()
    function selectFirstResult() {
        if (grid.count>0) {
            grid.currentIndex=0
            grid.positionViewAtIndex(0,GridView.Contain)
        }
    }
    onQueryChanged: {
        if (fileMode) queueFileSearch()
        Qt.callLater(dash.selectFirstResult)
    }
    function filterCatalog(list, text) {
        var terms=text.trim().toLowerCase().split(/\s+/).filter(t=>t.length>0)
        return list.filter(e=>terms.every(t=>(e.name+" "+e.description).toLowerCase().indexOf(t)>=0))
    }
    function activate(identity) {
        if (!results.some(e=>e.identity===identity)) return false
        const accepted=fileMode ? unityApplications.openFile(identity) : unityApplications.launch(identity)
        if (accepted) close()
        return accepted
    }
    function evidence() {
        return JSON.stringify({query:query,count:appCount,results:results.length,
            fixture:results.some(e=>e.identity==="org.unityqt.dashfixture.desktop")})
    }
    Item {
        id: frame
        anchors.fill: parent
        Rectangle {
            anchors.fill: parent
            // A near-opaque tint keeps light text legible over bright application windows.
            color: unityWallpaperController && unityWallpaperController.wallpaper.toString() !== ""
                ? Qt.rgba(unityWallpaperController.launcherColor.r, unityWallpaperController.launcherColor.g,
                          unityWallpaperController.launcherColor.b, 0.97)
                : "#e6332830"
            border.width: 1
            border.color: "#9a817d"
            radius: 6
        }
        ColumnLayout {
            visible: !dash.hudMode
            anchors.fill: parent
            anchors.margins: 20
            spacing: 14
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                    Kirigami.Icon { source: "edit-find"; Layout.preferredWidth: 24; Layout.preferredHeight: 24 }
                    Controls.TextField {
                        id: search
                        Layout.fillWidth: true
                        placeholderText: dash.fileMode ? "Search files by name" : "Search applications"
                        Keys.onDownPressed: {
                            if (grid.count>0) {
                                dash.selectFirstResult()
                                grid.forceActiveFocus()
                            }
                        }
                        Keys.onEscapePressed: dash.close()
                        onAccepted: {
                            if (dash.results.length>0) {
                                var index=Math.max(0,Math.min(grid.currentIndex,dash.results.length-1))
                                dash.activate(dash.results[index].identity)
                            }
                        }
                    }
                    Controls.ToolButton {
                        icon.name: "window-close"
                        onClicked: dash.close()
                        Accessible.name: "Close Dash"
                    }
            }
            RowLayout {
                Layout.fillWidth: true
                visible: unityApplications.nativeLauncher
                Controls.ButtonGroup { id: lenses }
                Controls.Button {
                    text: "Applications"
                    checkable: true
                    checked: !dash.fileMode
                    Controls.ButtonGroup.group: lenses
                    onClicked: { dash.fileMode=false; search.forceActiveFocus() }
                }
                Controls.Button {
                    text: "Files"
                    checkable: true
                    checked: dash.fileMode
                    Controls.ButtonGroup.group: lenses
                    onClicked: { dash.fileMode=true; search.forceActiveFocus() }
                }
            }
            Text {
                Layout.fillWidth: true
                text: dash.fileMode
                    ? (dash.fileQueryMatches && unityApplications.fileSearchPending ? "Searching files…" :
                       "Files — "+dash.results.length+(dash.fileQueryMatches && unityApplications.fileSearchLimited ? " (limited)" : ""))
                    : dash.query.trim() ? "Applications — "+dash.results.length : "Applications"
                color: "#f0ede8"
                font: dash.roleFont(17/13, true)
            }
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                GridView {
                    id: grid
                    anchors.fill: parent
                    clip: true
                    cellWidth: 112
                    cellHeight: 105
                    model: dash.results
                    currentIndex: count>0 ? 0 : -1
                    keyNavigationEnabled: true
                    Keys.onReturnPressed: if (currentIndex>=0 && currentIndex<dash.results.length)
                        dash.activate(dash.results[currentIndex].identity)
                    Keys.onEnterPressed: if (currentIndex>=0 && currentIndex<dash.results.length)
                        dash.activate(dash.results[currentIndex].identity)
                    Keys.onBacktabPressed: search.forceActiveFocus()
                    Keys.onEscapePressed: dash.close()
                    Keys.onPressed: event => {
                        if (event.text && event.text.charCodeAt(0)>=32 &&
                            !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))) {
                            search.forceActiveFocus()
                            search.insert(search.cursorPosition,event.text)
                            event.accepted=true
                        }
                    }
                    Controls.ScrollBar.vertical: Controls.ScrollBar {}
                    delegate: Item {
                        id: tile
                        required property var modelData
                        required property int index
                        width: grid.cellWidth
                        height: grid.cellHeight
                        Accessible.role: Accessible.Button
                        Accessible.name: modelData.name
                        Accessible.onPressAction: dash.activate(modelData.identity)
                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: 4
                            radius: 5
                            color: mouse.containsMouse || grid.currentIndex===tile.index ? "#40ffffff" : "transparent"
                        }
                        Kirigami.Icon {
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: 9
                            width: 48
                            height: 48
                            source: tile.modelData.icon || "application-x-executable"
                        }
                        Text {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.leftMargin: 6
                            anchors.rightMargin: 6
                            y: 61
                            height: 38
                            text: tile.modelData.name
                            textFormat: Text.PlainText
                            color: "#ffffff"
                            font: dash.roleFont(1, false)
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                            elide: Text.ElideRight
                            maximumLineCount: 2
                        }
                        MouseArea {
                            id: mouse
                            anchors.fill: parent
                            hoverEnabled: true
                            acceptedButtons: unityApplications.nativeLauncher && !dash.fileMode ? Qt.LeftButton | Qt.RightButton : Qt.LeftButton
                            onClicked: event => {
                                if (event.button===Qt.RightButton) {
                                    pinMenu.x=event.x
                                    pinMenu.y=event.y
                                    pinMenu.open()
                                } else dash.activate(tile.modelData.identity)
                            }
                        }
                        Controls.ToolTip.visible: dash.fileMode && mouse.containsMouse
                        Controls.ToolTip.delay: 600
                        Controls.ToolTip.text: (tile.modelData.description || "").replace(/&/g,"&amp;").replace(/</g,"&lt;").replace(/>/g,"&gt;")
                        Controls.Menu {
                            id: pinMenu
                            popupType: Controls.Popup.Window
                            Controls.MenuItem {
                                readonly property bool pinned: unityApplications.pinIds.indexOf(tile.modelData.identity)>=0
                                text: pinned ? "Unlock from Launcher" : "Keep in Launcher"
                                enabled: unityApplications.nativeLauncher && !dash.fileMode
                                onTriggered: unityApplications.setPinned(tile.modelData.identity,!pinned)
                            }
                        }
                    }
                }
                Text {
                    anchors.centerIn: parent
                    visible: dash.results.length===0
                    text: dash.fileMode
                        ? (dash.query.trim().length<2 ? "Enter at least two characters" :
                           (!dash.fileQueryMatches || unityApplications.fileSearchPending) ? "Searching…" : "No files found")
                        : dash.appCount ? "No applications found" : "Loading applications…"
                    color: "#dfdbd2"
                    font: dash.roleFont(16/13, false)
                }
            }
        }
        ColumnLayout {
            visible: dash.hudMode
            anchors.fill: parent
            anchors.margins: 20
            spacing: 12
            RowLayout {
                Layout.fillWidth: true
                Controls.TextField {
                    id: hudSearch
                    Layout.fillWidth: true
                    placeholderText: "Search application menus"
                    onTextChanged: {
                        hudList.currentIndex=0
                        hudList.positionViewAtBeginning()
                    }
                    Keys.onDownPressed: if (hudList.count>0)
                        hudList.currentIndex=Math.min(hudList.count-1,hudList.currentIndex+1)
                    Keys.onUpPressed: if (hudList.count>0)
                        hudList.currentIndex=Math.max(0,hudList.currentIndex-1)
                    Keys.onEscapePressed: dash.close()
                    onAccepted: if (text.trim() && hudList.currentIndex>=0)
                        dash.activateHud(dash.hudResults[hudList.currentIndex])
                }
                Controls.ToolButton {
                    icon.name: "window-close"
                    Accessible.name: "Close menu search"
                    onClicked: dash.close()
                }
            }
            Text {
                Layout.fillWidth: true
                text: !dash.hudHadTarget ? "This application has no exported menu"
                    : !dash.hudResults.length ? "No matching menu actions" : "Application menu actions"
                color: "#f0ede8"
                font: dash.roleFont(17/13,true)
            }
            ListView {
                id: hudList
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: dash.hudResults
                Controls.ScrollBar.vertical: Controls.ScrollBar {}
                onCurrentIndexChanged: if (currentIndex>=0) positionViewAtIndex(currentIndex,ListView.Contain)
                delegate: Controls.ItemDelegate {
                    required property var modelData
                    required property int index
                    width: hudList.width
                    text: modelData.label
                    highlighted: index===hudList.currentIndex
                    onClicked: dash.activateHud(modelData)
                }
            }
        }
    }
}
