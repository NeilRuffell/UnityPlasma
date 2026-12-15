import QtQuick
import org.kde.taskmanager as TaskManager

// Keep the native task model separate from the historically qualified surface.
Item {
    id: tracker
    visible: false
    width: 0
    height: 0
    property rect outputGeometry: Qt.rect(0,0,0,0)
    property string activeTitle: "Ubuntu Desktop"
    property bool hasActiveWindow: false
    property bool activeMaximized: false
    property bool canClose: false
    property bool canMinimize: false
    property bool canRestore: false
    property alias taskModel: tasks

    function activeTask() {
        for (var i=0; i<rows.count; ++i) {
            var item=rows.itemAt(i)
            if (item && item.selected) return item
        }
        return null
    }
    function taskByCaption(caption) {
        for (var i=0; i<rows.count; ++i) {
            var item=rows.itemAt(i)
            if (item && item.isWindow && item.caption === caption) return item
        }
        return null
    }
    function requestControl(action) {
        // Re-resolve the active row at dispatch; never reuse a stale index.
        var item=activeTask()
        if (!item || !item.maximized) return false
        var idx=tasks.makeModelIndex(item.index)
        if (action === "close" && item.closable) tasks.requestClose(idx)
        else if (action === "minimize" && item.minimizable && !item.minimized) tasks.requestToggleMinimized(idx)
        else if (action === "restore" && item.maximizable) tasks.requestToggleMaximized(idx)
        else return false
        return true
    }

    TaskManager.TasksModel {
        id: tasks
        groupMode: TaskManager.TasksModel.GroupDisabled
        filterByScreen: true
        screenGeometry: tracker.outputGeometry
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
        tracker.canClose = selected !== null && selected.closable
        tracker.canMinimize = selected !== null && selected.minimizable
        tracker.canRestore = selected !== null && selected.maximizable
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
            required property int index
            property bool isWindow: !!model.IsWindow
            property bool selected: isWindow && !!model.IsActive
            property bool minimized: !!model.IsMinimized
            property bool closable: !!model.IsClosable
            property bool minimizable: !!model.IsMinimizable
            property bool maximizable: !!model.IsMaximizable
            onClosableChanged: Qt.callLater(tracker.refresh)
            onMinimizableChanged: Qt.callLater(tracker.refresh)
            onMaximizableChanged: Qt.callLater(tracker.refresh)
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
