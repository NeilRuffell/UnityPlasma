import QtQuick
import QtQuick.Window

// Native first-level menu and one cascading submenu in one overlay surface.
Rectangle {
    id: root
    color: "transparent"
    property int selectedKey: -1
    property int selectedMenu: -1
    property int anchorX: 0
    property int selectedSub: -1
    property int subAnchorY: 0
    readonly property var subMenu: topMenu && selectedSub>=0 ?
        (topMenu.children.find(m=>m.id===selectedSub && m.enabled && m.visible && m.submenu) || null) : null
    readonly property var subRows: subMenu ? subMenu.children.filter(m=>m.visible) : []
    readonly property int mainHeight: neededHeight(rows)
    readonly property int subHeight: neededHeight(subRows)
    readonly property int subY: Math.max(0,Math.min(subAnchorY,mainHeight-2))
    onSubMenuChanged: {
        if (selectedSub>=0 && !subMenu) closeSub()
    }
    // The row model, not a deferred Column polish, determines surface size.
    readonly property int rowHeight: Math.max(28,Math.ceil(metrics.height+10))
    FontMetrics { id: metrics; font: Application.font }
    function neededHeight(items) {
        return 2 + items.reduce((sum,row)=>sum+(row.separator ? 8 : rowHeight),0)
    }
    readonly property int desiredHeight: selectedSub>=0 && subMenu ?
        Math.max(mainHeight,subY+subHeight) : mainHeight
    onDesiredHeightChanged: {
        if (unityPopupWindow.visible && selectedKey>=0)
            Qt.callLater(resizeOpenMenu)
    }
    function resizeOpenMenu() {
        if (unityPopupWindow.visible && selectedKey>=0 &&
                !unityPopupPositioner.showColumnsAt(anchorX,desiredHeight,selectedSub>=0 ? 2 : 1)) dismiss()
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
        if (selectedSub>=0) closeSub()
        if (selectedKey>=0) unityMenuBackend.closeMenu(selectedKey,selectedMenu)
        selectedKey=-1
        selectedMenu=-1
    }
    function closeSub() {
        if (selectedSub>=0) unityMenuBackend.closeSubmenu(selectedKey,selectedMenu,selectedSub)
        selectedSub=-1
        if (unityPopupWindow.visible && selectedKey>=0) resizeOpenMenu()
    }
    function openSub(row,y) {
        if (selectedSub===row.id) {
            closeSub()
            return true
        }
        if (selectedSub>=0) closeSub()
        if (!unityMenuBackend.prepareSubmenu(selectedKey,selectedMenu,row.id)) return false
        subAnchorY=Math.round(y)
        selectedSub=row.id
        subViewport.contentY=0
        if (!unityPopupPositioner.showColumnsAt(anchorX,
                Math.max(mainHeight,subY+neededHeight(row.children.filter(m=>m.visible))),2)) {
            closeSub()
            return false
        }
        return true
    }
    function choose(row,y) {
        if (!unityPopupWindow.visible || !row.visible || !row.enabled || row.separator)
            return false
        if (row.submenu) return openSub(row,y)
        const accepted=unityMenuBackend.clickItem(selectedKey,selectedMenu,row.id)
        if (accepted) dismiss()
        return accepted
    }
    function chooseSub(row) {
        if (!unityPopupWindow.visible || selectedSub<0 || !row.visible ||
            !row.enabled || row.separator || row.submenu) return false
        const accepted=unityMenuBackend.clickSubItem(selectedKey,selectedMenu,selectedSub,row.id)
        if (accepted) dismiss()
        return accepted
    }
    onTopMenuChanged: {
        if (selectedKey>=0 && !topMenu) dismiss()
    }
    clip: true
    Rectangle {
        id: mainPane
        width: Math.min(240,root.width)
        height: Math.min(root.mainHeight,root.height)
        color: "#383630"
        border.color: "#77736b"
        border.width: 1
    }
    Flickable {
        id: viewport
        x: 1; y: 1
        width: mainPane.width-2
        height: Math.max(0,mainPane.height-2)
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
                    color: (mouse.containsMouse && mouse.enabled) || root.selectedSub===entry.modelData.id ? "#62594b" : "transparent"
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
                    enabled: entry.modelData.enabled && !entry.modelData.separator
                    onClicked: entry.activate()
                }
                function activate() { return root.choose(modelData,mapToItem(root,0,0).y-1) }
            }
        }
        }
    }
    Rectangle {
        id: subPane
        visible: root.selectedSub>=0 && !!root.subMenu
        x: mainPane.width
        y: root.subY
        width: Math.max(0,root.width-x)
        height: Math.max(0,Math.min(root.subHeight,root.height-y))
        color: "#383630"
        border.color: "#77736b"
        border.width: 1
        Flickable {
            id: subViewport
            anchors.fill: parent
            anchors.margins: 1
            clip: true
            contentWidth: width
            contentHeight: subContent.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            Column {
                id: subContent
                width: subViewport.width
                Repeater {
                    id: subDelegates
                    model: root.subRows
                    delegate: Item {
                        id: subEntry
                        required property var modelData
                        width: subContent.width
                        height: modelData.separator ? 8 : root.rowHeight
                        Rectangle {
                            anchors.fill: parent
                            color: subMouse.containsMouse && subMouse.enabled ? "#62594b" : "transparent"
                        }
                        Rectangle {
                            visible: subEntry.modelData.separator
                            anchors.verticalCenter: parent.verticalCenter
                            x: 8; width: parent.width-16; height: 1
                            color: "#77736b"
                        }
                        Text {
                            visible: subEntry.modelData.toggleType==="checkmark" || subEntry.modelData.toggleType==="radio"
                            x: 8; width: 16
                            anchors.verticalCenter: parent.verticalCenter
                            text: subEntry.modelData.toggleType==="radio" ?
                                (subEntry.modelData.toggleState===1 ? "●" : "○") :
                                (subEntry.modelData.toggleState===1 ? "✓" : subEntry.modelData.toggleState===-1 ? "−" : "")
                            font: Application.font
                            color: "#dfdbd2"
                        }
                        Text {
                            x: 28; width: parent.width-38
                            anchors.verticalCenter: parent.verticalCenter
                            visible: !subEntry.modelData.separator
                            text: subEntry.modelData.label.replace(/_/g,"") + (subEntry.modelData.submenu ? "  ›" : "")
                            color: subEntry.modelData.enabled ? "#dfdbd2" : "#928d84"
                            font: Application.font
                            elide: Text.ElideRight
                        }
                        MouseArea {
                            id: subMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            enabled: subEntry.modelData.enabled && !subEntry.modelData.separator && !subEntry.modelData.submenu
                            onClicked: subEntry.activate()
                        }
                        function activate() { return root.chooseSub(modelData) }
                    }
                }
            }
        }
    }
    function submenuEvidence() {
        const items=[]
        for (let i=0;i<subDelegates.count;i++) {
            const d=subDelegates.itemAt(i)
            if (d) items.push({id:d.modelData.id,label:d.modelData.label,
                enabled:d.modelData.enabled,separator:d.modelData.separator,
                submenu:d.modelData.submenu,height:d.height,y:d.y+1})
        }
        return JSON.stringify({key:selectedKey,menu:selectedMenu,sub:selectedSub,
            width:width,height:height,mainWidth:mainPane.width,mainHeight:mainPane.height,
            subX:subPane.x,subY:subPane.y,subWidth:subPane.width,subHeight:subPane.height,
            contentHeight:subContent.implicitHeight,viewportHeight:subViewport.height,
            visible:subPane.visible,rows:items})
    }
    function fixtureSelectSub(label) {
        for (let i=0;i<subDelegates.count;i++) {
            const d=subDelegates.itemAt(i)
            if (d && d.modelData.label===label) return d.activate()
        }
        return false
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
