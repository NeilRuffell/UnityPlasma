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
    property int anchorX: 0
    // The row model, not a deferred Column polish, determines surface size.
    readonly property int rowHeight: Math.max(28,Math.ceil(metrics.height+10))
    FontMetrics { id: metrics; font: Application.font }
    function neededHeight(items) {
        return 2 + items.reduce((sum,row)=>sum+(row.separator ? 8 : rowHeight),0)
    }
    readonly property int desiredHeight: neededHeight(rows)
    onDesiredHeightChanged: {
        if (unityPopupWindow.visible && selectedKey>=0)
            Qt.callLater(resizeOpenMenu)
    }
    function resizeOpenMenu() {
        if (unityPopupWindow.visible && selectedKey>=0 &&
                !unityPopupPositioner.showAt(anchorX,desiredHeight)) dismiss()
    }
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
        anchorX=x
        viewport.contentY=0
        const selected=unityMenuBackend.menus.find(m=>m.id===id && m.visible && m.enabled)
        const items=selected ? selected.children.filter(m=>m.visible) : []
        if (!items.length || !unityPopupPositioner.showAt(x,neededHeight(items))) {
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
    clip: true
    Flickable {
        id: viewport
        anchors.fill: parent
        anchors.margins: 1
        clip: true
        contentHeight: content.implicitHeight
        contentWidth: width
        boundsBehavior: Flickable.StopAtBounds
        Column {
        id: content
        width: viewport.width
        Repeater {
            id: delegates
            model: root.rows
            delegate: Item {
                id: entry
                required property var modelData
                width: content.width
                height: modelData.separator ? 8 : root.rowHeight
                Text {
                    visible: entry.modelData.toggleType==="checkmark" || entry.modelData.toggleType==="radio"
                    x: 8
                    width: 16
                    anchors.verticalCenter: parent.verticalCenter
                    text: entry.modelData.toggleType==="radio" ?
                        (entry.modelData.toggleState===1 ? "●" : "○") :
                        (entry.modelData.toggleState===1 ? "✓" : entry.modelData.toggleState===-1 ? "−" : "")
                    color: "#dfdbd2"
                    font: Application.font
                }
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
                    x: 28
                    width: parent.width-38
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
    }
    function evidence() {
        const rendered=[]
        for (let i=0;i<delegates.count;i++) {
            const d=delegates.itemAt(i)
            if (d) rendered.push({id:d.modelData.id,label:d.modelData.label,
                enabled:d.modelData.enabled,separator:d.modelData.separator,
                submenu:d.modelData.submenu,height:d.height,y:d.y+1,
                toggleType:d.modelData.toggleType,toggleState:d.modelData.toggleState})
        }
        return JSON.stringify({key:selectedKey,menu:selectedMenu,rows:rendered,
            width:width,height:height,desiredHeight:desiredHeight,contentHeight:content.implicitHeight,
            viewportHeight:viewport.height})
    }
    function fixtureSelect(label) {
        for (let i=0;i<delegates.count;i++) {
            const d=delegates.itemAt(i)
            if (d && d.modelData.label===label) return d.activate()
        }
        return false
    }
}
