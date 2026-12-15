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
    readonly property var results: filterCatalog(catalog,query)
    readonly property int appCount: catalog.length
    focus: true
    function openDash() {
        query=""
        search.forceActiveFocus()
    }
    Connections {
        target: unityDashWindow
        function onVisibilityChanged() { if (unityDashWindow.visible) openDash() }
    }
    Keys.onEscapePressed: close()
    function filterCatalog(list, text) {
        var terms=text.trim().toLowerCase().split(/\s+/).filter(t=>t.length>0)
        return list.filter(e=>terms.every(t=>(e.name+" "+e.description).toLowerCase().indexOf(t)>=0))
    }
    function activate(identity) {
        if (!results.some(e=>e.identity===identity)) return false
        const accepted=unityApplications.launch(identity)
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
            color: "#e6332830" // provisional fixed backdrop; no wallpaper blur yet
            border.width: 1
            border.color: "#9a817d"
            radius: 6
        }
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 14
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 48
                color: "#282326"
                border.color: "#a5a09a"
                radius: 5
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 8
                    spacing: 8
                    Kirigami.Icon { source: "edit-find"; Layout.preferredWidth: 24; Layout.preferredHeight: 24 }
                    Controls.TextField {
                        id: search
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        placeholderText: "Search applications"
                        placeholderTextColor: "#b9b4af"
                        color: "#ffffff"
                        font: dash.roleFont(19/13, false)
                        background: Item {}
                        onAccepted: {
                            if (dash.results.length>0) {
                                var index=Math.max(0,Math.min(grid.currentIndex,dash.results.length-1))
                                dash.activate(dash.results[index].identity)
                            }
                        }
                    }
                    Controls.ToolButton {
                        text: "×"
                        onClicked: dash.close()
                        Accessible.name: "Close Dash"
                    }
                }
            }
            Text {
                Layout.fillWidth: true
                text: dash.query.trim() ? "Applications — "+dash.results.length : "Applications"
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
                            onClicked: dash.activate(tile.modelData.identity)
                        }
                    }
                }
                Text {
                    anchors.centerIn: parent
                    visible: dash.results.length===0
                    text: dash.appCount ? "No applications found" : "Loading applications…"
                    color: "#dfdbd2"
                    font: dash.roleFont(16/13, false)
                }
            }
        }
    }
}
