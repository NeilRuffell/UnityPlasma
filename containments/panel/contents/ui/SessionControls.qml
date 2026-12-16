import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

Item {
    id: root
    width: 24
    height: 24
    property int iconSize: 0 // bound to PanelSurface.panelIconSize
    readonly property bool backendReady: backend.ready
    readonly property var actions: backend.actions
    readonly property bool menuOpen: menu.visible
    property string lastDispatched: ""
    signal actionDispatched(string action)
    function requestMenu() {
        if (menu.visible) menu.close()
        else menu.open()
    }
    function requestAction(action) {
        if (!menu.visible || !backend.allowed(action)) return false
        // Capability rechecked by the backend at the point of dispatch.
        menu.close()
        var accepted=backend.dispatch(action)
        if (accepted) {
            lastDispatched=action
            actionDispatched(action)
        }
        return accepted
    }
    function capture(callback) {
        return menu.visible && menu.contentItem ? menu.contentItem.grabToImage(callback) : false
    }
    SessionBackend { id: backend }
    Rectangle {
        anchors.fill: parent
        color: mouse.containsMouse || root.menuOpen ? "#28ffffff" : "transparent"
    }
    Kirigami.Icon {
        anchors.centerIn: parent
        objectName: "unityPanelIcon"
        width: root.iconSize; height: root.iconSize
        source: "system-shutdown-symbolic"
        fallback: "system-shutdown"
    }
    Accessible.role: Accessible.Button
    Accessible.name: "Session menu"
    Accessible.onPressAction: root.requestMenu()
    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        onClicked: root.requestMenu()
    }
    Controls.Menu {
        id: menu
        parent: root
        popupType: Controls.Popup.Window
        width: 220
        x: root.width-width
        y: root.height
        Instantiator {
            model: root.actions
            delegate: Controls.MenuItem {
                required property var modelData
                text: modelData.label
                enabled: backend.ready && modelData.available
                onTriggered: root.requestAction(modelData.id)
            }
            onObjectAdded: (index,object) => menu.insertItem(index,object)
            onObjectRemoved: (index,object) => menu.removeItem(object)
        }
    }
}
