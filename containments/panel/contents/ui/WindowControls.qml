import QtQuick
import "generated/buttons/assets.js" as Art

Row {
    id: root
    spacing: 0
    property bool canClose: false
    property bool canMinimize: false
    property bool canRestore: false
    readonly property bool artworkReady: closeButton.ready && minimizeButton.ready && restoreButton.ready
    signal activated(string action)

    component ControlButton: Item {
        id: button
        required property string action
        required property string role
        property bool allowed: false
        readonly property string suffix: !allowed ? "_unfocused" :
            mouse.pressed ? "_focused_pressed" : mouse.containsMouse ? "_focused_prelight" : ""
        readonly property bool ready: artwork.status === Image.Ready
        // Initial 18x18 slot follows the original 16+2 fallback geometry.
        // Actual theme intrinsic dimensions will be checked from evidence.
        width: 18
        height: 18
        Image {
            id: artwork
            anchors.fill: parent
            fillMode: Image.PreserveAspectFit
            source: Qt.resolvedUrl("generated/buttons/" + Art.files[button.role + button.suffix])
        }
        Accessible.role: Accessible.Button
        Accessible.name: action === "restore" ? "Restore window" : action === "close" ? "Close window" : "Minimize window"
        Accessible.onPressAction: if (button.allowed) root.activated(button.action)
        MouseArea {
            id: mouse
            anchors.fill: parent
            enabled: button.allowed
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton
            onClicked: root.activated(button.action)
        }
    }
    ControlButton { id: closeButton; action: "close"; role: "close"; allowed: root.canClose }
    ControlButton { id: minimizeButton; action: "minimize"; role: "minimize"; allowed: root.canMinimize }
    ControlButton { id: restoreButton; action: "restore"; role: "unmaximize"; allowed: root.canRestore }
}
