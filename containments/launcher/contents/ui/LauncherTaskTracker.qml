import QtQuick
import org.kde.taskmanager as TaskManager

Item {
    id: root
    visible: false
    width: 0
    height: 0
    property var entries: []
    property int nextKey: 0
    TaskManager.TasksModel {
        id: tasks
        groupMode: TaskManager.TasksModel.GroupDisabled
        filterByScreen: false
        filterByVirtualDesktop: false
        filterByActivity: false
    }
    function pinFor(id) {
        var name = id.toLowerCase().replace(/\.desktop$/, "")
        if (name === "org.kde.dolphin" || name === "dolphin") return "files"
        if (name === "firefox" || name === "org.mozilla.firefox") return "firefox"
        if (name === "org.kde.konsole" || name === "konsole") return "terminal"
        if (name === "org.kde.systemsettings" || name === "systemsettings") return "settings"
        return ""
    }
    function refresh() {
        var result=[]
        for (var i=0; i<rows.count; ++i) {
            var item=rows.itemAt(i)
            if (item && item.isWindow) result.push({
                key:item.key, caption:item.caption, pin:pinFor(item.appId),
                icon:item.icon, active:item.active, minimized:item.minimized
            })
        }
        entries=result
    }
    function activateOrMinimize(key) {
        for (var i=0; i<rows.count; ++i) {
            var item=rows.itemAt(i)
            if (!item || !item.isWindow || item.key!==key) continue
            var idx=tasks.makeModelIndex(item.index)
            if (item.active && !item.minimized && item.minimizable)
                tasks.requestToggleMinimized(idx)
            else tasks.requestActivate(idx)
            return
        }
    }
    Repeater {
        id: rows
        model: tasks
        delegate: Item {
            required property var model
            required property int index
            property int key: -1
            property bool isWindow: !!model.IsWindow
            property string appId: String(model.AppId ?? "")
            property string caption: String(model.display ?? "")
            property var icon: model.decoration
            property bool active: !!model.IsActive
            property bool minimized: !!model.IsMinimized
            property bool minimizable: !!model.IsMinimizable
            Component.onCompleted: { key=root.nextKey++; Qt.callLater(root.refresh) }
            onIsWindowChanged: Qt.callLater(root.refresh)
            onAppIdChanged: Qt.callLater(root.refresh)
            onCaptionChanged: Qt.callLater(root.refresh)
            onIconChanged: Qt.callLater(root.refresh)
            onActiveChanged: Qt.callLater(root.refresh)
            onMinimizedChanged: Qt.callLater(root.refresh)
        }
        onItemAdded: Qt.callLater(root.refresh)
        onItemRemoved: Qt.callLater(root.refresh)
    }
    Component.onCompleted: Qt.callLater(refresh)
}
