import QtQuick
import QtQuick.Window

// First-level native menu candidate. Submenus are not actionable yet.
Rectangle {
    id: root
    color: "#383630"
    border.color: "#77736b"
    border.width: 1
    property int selectedKey: -1
    property int selectedMenu: -1
    readonly property var topMenu: unityMenuBackend.windowKey===selectedKey ?
        (unityMenuBackend.menus.find(m=>m.id===selectedMenu && m.enabled && m.visible) || null) : null
    readonly property var rows: topMenu ? topMenu.children.filter(m=>m.visible) : []
    function openAt(key,id,x) {
        if (selectedKey===key && selectedMenu===id && unityPopupWindow.visible) {
            dismiss()
            return true
        }
        if (unityPopupWindow.visible) dismiss()
        if (!unityMenuBackend.prepareMenu(key,id)) return false
        selectedMenu=id
        selectedKey=key
        if (!rows.length || !unityPopupPositioner.showAt(x,Math.ceil(content.height+2))) {
            dismiss()
            return false
        }
        return true
    }
    function dismiss() {
        unityPopupPositioner.dismiss()
        if (selectedKey>=0) unityMenuBackend.closeMenu(selectedKey,selectedMenu)
        selectedKey=-1
        selectedMenu=-1
    }
    function choose(row) {
        if (!unityPopupWindow.visible || !row.visible || !row.enabled || row.separator || row.submenu)
            return false
        const accepted=unityMenuBackend.clickItem(selectedKey,selectedMenu,row.id)
        if (accepted) dismiss()
        return accepted
    }
    onTopMenuChanged: {
        if (selectedKey>=0 && !topMenu) dismiss()
    }
    Column {
        id: content
        x: 1; y: 1
        width: parent.width-2
        Repeater {
            id: delegates
            model: root.rows
            delegate: Item {
                id: entry
                required property var modelData
                width: content.width
                height: modelData.separator ? 8 : Math.max(28,label.implicitHeight+10)
                Rectangle {
                    anchors.fill: parent
                    color: mouse.containsMouse && mouse.enabled ? "#62594b" : "transparent"
                }
                Rectangle {
                    visible: entry.modelData.separator
                    anchors.verticalCenter: parent.verticalCenter
                    x: 8; width: parent.width-16; height: 1
                    color: "#77736b"
                }
                Text {
                    id: label
                    x: 10
                    width: parent.width-20
                    anchors.verticalCenter: parent.verticalCenter
                    text: entry.modelData.label.replace(/_/g,"") + (entry.modelData.submenu ? "  ›" : "")
                    visible: !entry.modelData.separator
                    elide: Text.ElideRight
                    font: Application.font
                    color: entry.modelData.enabled ? "#dfdbd2" : "#928d84"
                }
                MouseArea {
                    id: mouse
                    anchors.fill: parent
                    hoverEnabled: true
                    enabled: entry.modelData.enabled && !entry.modelData.separator && !entry.modelData.submenu
                    onClicked: root.choose(entry.modelData)
                }
                function activate() { return root.choose(modelData) }
            }
        }
    }
    function evidence() {
        const rendered=[]
        for (let i=0;i<delegates.count;i++) {
            const d=delegates.itemAt(i)
            if (d) rendered.push({id:d.modelData.id,label:d.modelData.label,
                enabled:d.modelData.enabled,separator:d.modelData.separator,
                submenu:d.modelData.submenu,height:d.height})
        }
        return JSON.stringify({key:selectedKey,menu:selectedMenu,rows:rendered,
            width:width,height:height})
    }
    function fixtureSelect(label) {
        for (let i=0;i<delegates.count;i++) {
            const d=delegates.itemAt(i)
            if (d && d.modelData.label===label) return d.activate()
        }
        return false
    }
}
