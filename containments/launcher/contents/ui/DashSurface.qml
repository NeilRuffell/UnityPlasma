import QtQuick
import QtQuick.Window
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.private.kicker as Kicker

// Native application catalog; custom presentation, no manual Exec parsing.
Controls.Popup {
    id: dash
    property var appletInterface
    function roleFont(ratio, heading) {
        const base = Application.font
        if (ratio === 1 && !heading) return base
        const options = {family: base.family, bold: heading || base.bold, italic: base.italic}
        if (base.pointSize > 0) options.pointSize = base.pointSize * ratio
        else options.pixelSize = Math.max(1, Math.round(base.pixelSize * ratio))
        return Qt.font(options)
    }
    property var apps: null
    property var catalog: []
    property alias query: search.text
    readonly property var results: filterCatalog(catalog,query)
    readonly property int appCount: catalog.length
    popupType: Controls.Popup.Window
    x: parent ? parent.width : 64
    y: 0
    width: Math.min(900, Math.max(280, parent ? parent.Screen.width-parent.width : 900))
    height: Math.min(570, Math.max(220, parent ? parent.height : 570))
    padding: 0
    readonly property real contentWidthMeasured: frame.width
    readonly property real contentHeightMeasured: frame.height
    focus: true
    modal: false
    closePolicy: Controls.Popup.CloseOnEscape | Controls.Popup.CloseOnPressOutside
    function openDash() {
        query=""
        open()
    }
    function filterCatalog(list, text) {
        var terms=text.trim().toLowerCase().split(/\s+/).filter(t=>t.length>0)
        return list.filter(e=>terms.every(t=>(e.name+" "+e.description).toLowerCase().indexOf(t)>=0))
    }
    function refreshCatalogModel() {
        var found=null
        // Recent/favorite/system groups are disabled; discover the flat
        // all-applications model by its stable internal description.
        for (var row=0;row<rootModel.count;++row) {
            var childModel=rootModel.modelForRow(row)
            if (childModel && childModel.description==="KICKER_ALL_MODEL") {
                found=childModel
                break
            }
        }
        if (!found && rootModel.count>0) found=rootModel.modelForRow(0)
        apps=found
        Qt.callLater(rebuildCatalog)
    }
    function rebuildCatalog() {
        var items=[]
        for (var i=0;i<appRows.count;++i) {
            var item=appRows.objectAt(i)
            if (item && item.identity && item.name && !item.nonApplication)
                items.push({identity:item.identity,name:item.name,description:item.description,icon:item.icon})
        }
        catalog=items
    }
    function activate(identity) {
        if (!visible || !apps || !results.some(e=>e.identity===identity)) return false
        for (var i=0;i<appRows.count;++i) {
            var item=appRows.objectAt(i)
            if (!item || item.identity!==identity || item.nonApplication) continue
            var launched=apps.trigger(item.index,"",null)
            if (launched) close()
            return launched
        }
        return false
    }
    function capture(callback) {
        return visible && frame.width>0 && frame.height>0
            ? frame.grabToImage(callback) : false
    }
    Kicker.RootModel {
        id: rootModel
        appletInterface: dash.appletInterface
        autoPopulate: false
        appNameFormat: 0
        flat: true
        sorted: true
        showSeparators: false
        showTopLevelItems: true
        showAllApps: true
        showAllAppsCategorized: false
        showRecentApps: false
        showRecentDocs: false
        showPowerSession: false
        showFavoritesPlaceholder: false
        onRefreshed: Qt.callLater(dash.refreshCatalogModel)
        Component.onCompleted: refresh()
    }
    Instantiator {
        id: appRows
        model: dash.apps
        delegate: QtObject {
            required property int index
            required property var model
            property string identity: String(model.favoriteId || model.url || "")
            property string name: String(model.display || "")
            property string description: String(model.description || "")
            property var icon: model.decoration
            property bool nonApplication: !!model.isParent || !!model.isSeparator || !!model.disabled
            onIdentityChanged: Qt.callLater(dash.rebuildCatalog)
            onNameChanged: Qt.callLater(dash.rebuildCatalog)
            onDescriptionChanged: Qt.callLater(dash.rebuildCatalog)
            onIconChanged: Qt.callLater(dash.rebuildCatalog)
            onNonApplicationChanged: Qt.callLater(dash.rebuildCatalog)
        }
        onObjectAdded: Qt.callLater(dash.rebuildCatalog)
        onObjectRemoved: Qt.callLater(dash.rebuildCatalog)
    }
    onOpened: search.forceActiveFocus()
    // A non-layout root prevents Qt Quick Layouts from resizing the
    // popup's content item to the implicit size of the filtered children.
    // Capture this same painted root, including the background.
    background: Item {}
    contentItem: Item {
        id: frame
        width: dash.availableWidth
        height: dash.availableHeight
        implicitWidth: dash.width
        implicitHeight: dash.height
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
