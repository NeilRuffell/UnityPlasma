import QtQuick
import org.kde.taskmanager as TaskManager

// Keep the native task model separate from the historically qualified surface.
Item {
    id: tracker
    visible: false
    width: 0
    height: 0
    property string activeTitle: "Ubuntu Desktop"
    property bool hasActiveWindow: false
    property bool activeMaximized: false

    TaskManager.TasksModel {
        id: tasks
        groupMode: TaskManager.TasksModel.GroupDisabled
        filterByScreen: false
        filterByVirtualDesktop: false
        filterByActivity: false
    }
    function refresh() {
        var selected = null
        for (var i = 0; i < rows.count; ++i) {
            var item = rows.itemAt(i)
            if (item && item.selected) {
                selected = item
                break
            }
        }
        tracker.hasActiveWindow = selected !== null
        tracker.activeMaximized = selected !== null && selected.maximized
        tracker.activeTitle = selected !== null && selected.caption.length ?
            selected.caption : "Ubuntu Desktop"
    }
    Repeater {
        id: rows
        model: tasks
        delegate: Item {
            required property var model
            property bool selected: !!model.IsWindow && !!model.IsActive
            property bool maximized: !!model.IsMaximized
            property string caption: String(model.display ?? "")
            onSelectedChanged: Qt.callLater(tracker.refresh)
            onMaximizedChanged: Qt.callLater(tracker.refresh)
            onCaptionChanged: Qt.callLater(tracker.refresh)
        }
        onItemAdded: Qt.callLater(tracker.refresh)
        onItemRemoved: Qt.callLater(tracker.refresh)
    }
    Component.onCompleted: Qt.callLater(refresh)
}
