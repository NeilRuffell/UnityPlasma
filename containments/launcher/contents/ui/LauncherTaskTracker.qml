import QtQuick
import org.kde.taskmanager as TaskManager

Item {
    id: root
    visible: false
    width: 0
    height: 0
    property rect outputGeometry: Qt.rect(0,0,0,0)
    property var entries: []
    property int nextKey: 0
    property var pinDesktopIds: ({
        files: "org.kde.dolphin.desktop",
        firefox: "firefox.desktop",
        terminal: "org.kde.konsole.desktop",
        settings: "systemsettings.desktop"
    })
    property var availablePins: []
    readonly property var launcherUrls: Object.keys(pinDesktopIds).map(
        id => "applications:" + pinDesktopIds[id])
    function launcherPin(item) {
        var url=String(item.launcherUrl).split("?")[0]
        for (var id of Object.keys(pinDesktopIds)) {
            if (url === "applications:"+pinDesktopIds[id] ||
                url.endsWith("/"+pinDesktopIds[id])) return id
        }
        return pinFor(item.appId)
    }
    function launchPin(id) {
        if (entries.some(e => e.pin === id)) return false
        for (var i=0; i<rows.count; ++i) {
            var item=rows.itemAt(i)
            if (item && item.isLauncher && launcherPin(item)===id) {
                tasks.requestActivate(tasks.makeModelIndex(item.index))
                return true
            }
        }
        return false
    }
    TaskManager.TasksModel {
        id: tasks
        launcherList: root.launcherUrls
        groupMode: TaskManager.TasksModel.GroupDisabled
        filterByScreen: true
        screenGeometry: root.outputGeometry
        filterByVirtualDesktop: false
        filterByActivity: false
    }
    function pinFor(id) {
        var name = id.toLowerCase().replace(/\.desktop$/, "")
        for (var key of Object.keys(pinDesktopIds)) {
            if (name === pinDesktopIds[key].toLowerCase().replace(/\.desktop$/, "")) return key
        }
        if (name === "org.kde.dolphin" || name === "dolphin") return "files"
        if (name === "firefox" || name === "org.mozilla.firefox") return "firefox"
        if (name === "org.kde.konsole" || name === "konsole") return "terminal"
        if (name === "org.kde.systemsettings" || name === "systemsettings") return "settings"
        return ""
    }
    function refresh() {
        var result=[], pins=[]
        for (var i=0; i<rows.count; ++i) {
            var item=rows.itemAt(i)
            if (item && item.isLauncher) {
                var pin=launcherPin(item)
                if (pin && pins.indexOf(pin)<0) pins.push(pin)
            }
            if (item && item.isWindow) result.push({
                key:item.key, caption:item.caption, pin:pinFor(item.appId), appId:item.appId,
                icon:item.icon, active:item.active, minimized:item.minimized
            })
        }
        entries=result
        availablePins=pins
    }
    function selectWindow(key) {
        for (var i=0;i<rows.count;++i) {
            var item=rows.itemAt(i)
            if (item && item.isWindow && item.key===key) {
                tasks.requestActivate(tasks.makeModelIndex(item.index))
                return true
            }
        }
        return false
    }
    function closeWindow(key) {
        for (var i=0;i<rows.count;++i) {
            var item=rows.itemAt(i)
            if (item && item.isWindow && item.key===key && item.closable) {
                tasks.requestClose(tasks.makeModelIndex(item.index))
                return true
            }
        }
        return false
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
            property bool isLauncher: !!model.IsLauncher
            property var launcherUrl: model.LauncherUrlWithoutIcon ?? model.LauncherUrl ?? ""
            onIsLauncherChanged: Qt.callLater(root.refresh)
            onLauncherUrlChanged: Qt.callLater(root.refresh)
            property string appId: String(model.AppId ?? "")
            property string caption: String(model.display ?? "")
            property var icon: model.decoration
            property bool active: !!model.IsActive
            property bool minimized: !!model.IsMinimized
            property bool minimizable: !!model.IsMinimizable
            property bool closable: !!model.IsClosable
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
