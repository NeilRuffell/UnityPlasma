import QtQuick
import QtQuick.Window
import org.kde.kirigami as Kirigami

PanelSurface {
    id: surface
    useSystemFonts: true
    liveIndicators: true
    sessionEnabled: false
    standaloneSessionAttached: !!unitySessionMenu
    Item {
        id: sessionButton
        parent: surface.sessionSlot
        anchors.fill: parent
        Kirigami.Icon {
            anchors.centerIn: parent
            objectName: "unityPanelIcon"
            width: surface.panelIconSize; height: surface.panelIconSize
            source: "system-shutdown"
        }
        Accessible.role: Accessible.Button
        Accessible.name: "Session menu"
        function openMenu() {
            if (!unitySessionMenu) return false
            const p=mapToItem(surface,0,0)
            return unitySessionMenu.openAt(Math.round(p.x))
        }
        Accessible.onPressAction: openMenu()
        MouseArea {
            anchors.fill: parent
            enabled: !!unitySessionMenu
            onClicked: sessionButton.openMenu()
        }
    }
    function fixtureSessionPoint() {
        if (!unitySessionMenu) return ""
        const p=sessionButton.mapToItem(surface,12,12)
        return JSON.stringify({x:Math.round(p.x),y:Math.round(p.y)})
    }
    readonly property var nativeIndicators: unityIndicators && unityTrayPrimary ? unityIndicators.items : []
    standaloneIndicatorsAttached: nativeIndicators.length>0
    Binding { target: surface.indicatorSlot; property: "width"; value: surface.nativeIndicators.length*24 }
    Row {
        parent: surface.indicatorSlot
        height: parent.height
        Repeater {
            model: surface.nativeIndicators
            delegate: Item {
                id: indicator
                required property var modelData
                width: 24
                height: 24
                Kirigami.Icon {
                    anchors.centerIn: parent
                    objectName: "unityPanelIcon"
                    width: surface.panelIconSize; height: surface.panelIconSize
                    source: indicator.modelData.icon
                }
                Accessible.role: Accessible.Button
                Accessible.name: modelData.accessibleName
                function openMenu() {
                    if (!unityIndicatorMenu) return false
                    const p=mapToItem(surface,0,0)
                    return unityIndicatorMenu.openAt(modelData.id,Math.round(p.x))
                }
                Accessible.onPressAction: openMenu()
                MouseArea {
                    id: indicatorMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    enabled: !!unityIndicatorMenu
                    onClicked: indicator.openMenu()
                }
            }
        }
    }
    MouseArea {
        parent: surface.clockSlot
        anchors.fill: parent
        enabled: !!unityIndicatorMenu
        onClicked: {
            const p=mapToItem(surface,0,0)
            unityIndicatorMenu.openAt("clock",Math.round(p.x))
        }
    }
    readonly property var nativeTray: unityTrayModel && unityTrayPrimary ? unityTrayModel.items : []
    trayAttached: nativeTray.length>0
    Binding { target: surface.traySlot; property: "width"; value: Math.min(224,surface.nativeTray.length*24); when: !!unityTrayModel }
    Row {
        parent: surface.traySlot
        height: parent.height
        Repeater {
            id: trayIcons
            model: surface.nativeTray
            delegate: Item {
                id: trayItem
                required property var modelData
                width: 24
                height: 24
                function activateAt(x,y) {
                    if (!surface.trayAttached || !iconReady || modelData.menuOnly) return false
                    const pos=mapToGlobal(x,y)
                    return unityTrayModel.activate(modelData.key,Math.round(pos.x),Math.round(pos.y))
                }
                function contextAt() {
                    if (!iconReady || !unityTrayMenu) return false
                    const p=mapToItem(surface,0,0)
                    return unityTrayMenu.openAt(modelData.key,Math.round(p.x))
                }
                MouseArea {
                    id: trayMouse
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
                    hoverEnabled: true
                    enabled: trayItem.iconReady
                    onClicked: mouse => {
                        if (mouse.button===Qt.RightButton ||
                            (mouse.button===Qt.LeftButton && trayItem.modelData.menuOnly)) trayItem.contextAt()
                        else if (mouse.button===Qt.LeftButton) trayItem.activateAt(mouse.x,mouse.y)
                        else if (mouse.button===Qt.MiddleButton) {
                            const p=trayItem.mapToGlobal(mouse.x,mouse.y)
                            unityTrayModel.secondary(trayItem.modelData.key,Math.round(p.x),Math.round(p.y))
                        }
                    }
                    onWheel: wheel => {
                        const d=wheel.angleDelta
                        const vertical=Math.abs(d.y)>=Math.abs(d.x)
                        wheel.accepted=unityTrayModel.scroll(trayItem.modelData.key,vertical?d.y:d.x,vertical?"vertical":"horizontal")
                    }
                }
                readonly property bool iconReady: modelData.source ? pixmap.status===Image.Ready : !!modelData.iconName
                Image {
                    id: pixmap
                    anchors.centerIn: parent
                    objectName: "unityPanelIcon"
                    width: surface.panelIconSize; height: surface.panelIconSize
                    source: parent.modelData.source
                    fillMode: Image.PreserveAspectFit
                    visible: !!parent.modelData.source
                }
                Kirigami.Icon {
                    anchors.centerIn: parent
                    objectName: "unityPanelIcon"
                    width: surface.panelIconSize; height: surface.panelIconSize
                    source: parent.modelData.iconName
                    visible: !parent.modelData.source && !!parent.modelData.iconName
                }
            }
        }
    }
    // Qualification hook uses the same rendered delegate's action as the
    // mouse handler; it is not a physical pointer-event test.
    function fixtureTrayActivate(pid) {
        if (!unityTrayPrimary || pid<=0) return false
        for (let i=0;i<trayIcons.count;i++) {
            const item=trayIcons.itemAt(i)
            if (item && item.modelData.pid===pid && item.iconReady)
                return item.activateAt(item.width/2,item.height/2)
        }
        return false
    }
    function fixtureTrayPoint(pid) {
        if (!unityTrayPrimary || pid<=0) return ""
        for (let i=0;i<trayIcons.count;i++) {
            const d=trayIcons.itemAt(i)
            if (d && d.modelData.pid===pid && d.iconReady) {
                const p=d.mapToItem(surface,d.width/2,d.height/2)
                return JSON.stringify({x:Math.round(p.x),y:Math.round(p.y)})
            }
        }
        return ""
    }
    function trayEvidence() {
        const rows=[]
        for (let i=0;i<trayIcons.count;i++) {
            const item=trayIcons.itemAt(i)
            if (item) rows.push({key:item.modelData.key,pid:item.modelData.pid,
                status:item.modelData.status,ready:item.iconReady,
                pixmap:!!item.modelData.source,w:item.modelData.iconWidth,h:item.modelData.iconHeight,
                iconCenter:item.modelData.iconCenter,iconToken:Qt.md5(item.modelData.source || ""),
                menuPath:item.modelData.menuPath})
        }
        return JSON.stringify({primary:unityTrayPrimary,visible:surface.trayAttached,rows:rows})
    }
    readonly property var localWindows: {
        const result=[]
        const sx=surface.Screen.virtualX, sy=surface.Screen.virtualY
        const sw=surface.Screen.width, sh=surface.Screen.height
        for (const row of unityWindowBackend.entries) {
            const g=row.geometry
            const x=g.x+g.width/2, y=g.y+g.height/2
            if (x>=sx && x<sx+sw && y>=sy && y<sy+sh) result.push(row)
        }
        return result
    }
    function fixtureRow() {
        for (const row of localWindows)
            if (row.caption==="UnityQt Reload Fixture") return row
        return null
    }

    readonly property var activeRow: localWindows.find(e=>e.active && !e.minimized) || null
    // The panel names the active application, not its document title. The
    // name is the desktop entry's localized Name, matched to the Wayland app_id
    // the same generic way the launcher matches exact desktop IDs (desktop ID,
    // then a unique StartupWMClass); no per-application aliases or exceptions.
    // Without a desktop entry the app_id is shown, and the caption only when
    // the window publishes no app_id at all.
    function normalizeAppId(id) {
        return String(id || "").toLowerCase().replace(/\.desktop$/, "")
    }
    function applicationName(row) {
        if (!row) return ""
        const id=normalizeAppId(row.appId)
        const catalog=typeof unityApplications !== "undefined" && unityApplications ? unityApplications.catalog : []
        if (id) {
            const exact=catalog.find(e=>normalizeAppId(e.identity)===id)
            if (exact && exact.name) return exact.name
            const matches=catalog.filter(e=>normalizeAppId(e.startupWMClass)===id)
            if (matches.length===1 && matches[0].name) return matches[0].name
            return String(row.appId).replace(/\.desktop$/i, "")
        }
        return row.caption || ""
    }
    titleText: activeRow ? applicationName(activeRow) : "Ubuntu Desktop"
    readonly property var nativeMenus: unityMenuBackend && activeRow &&
        unityMenuBackend.windowKey===activeRow.key ? unityMenuBackend.menus : []
    // Persistent global menu: the active window's menus are always shown, to
    // the right of the application name, or beside the window controls when
    // the window is maximized. No hover reveal. See docs/persistent-global-menu.md.
    persistentMenus: true
    menuContentWidth: menuRow.width
    readonly property bool menuPopupOpen: !!unityMenuPopup && unityMenuPopup.popupVisible
    menuVisible: nativeMenus.length>0
    function displayMenuLabel(value) {
        const label=String(value || "")
        let result=""
        for (let i=0;i<label.length;++i) {
            if (label[i]!=="_") result+=label[i]
            else if (i+1<label.length && label[i+1]==="_") { result+="_"; ++i }
            else if (i+1===label.length) result+="_"
        }
        return result
    }
    Row {
        id: menuRow
        parent: surface.menuSlot
        height: parent.height
        spacing: 0
        Repeater {
            id: menuLabels
            model: surface.nativeMenus
            delegate: Item {
                id: menuLabel
                required property var modelData
                readonly property string text: label.text
                width: label.implicitWidth+12
                height: surface.height
                readonly property bool selected: surface.menuPopupOpen &&
                    unityMenuPopup.openMenuId===modelData.id
                Rectangle {
                    anchors.fill: parent
                    color: Kirigami.Theme.highlightColor
                    opacity: menuLabel.selected ? 0.34 : menuMouse.containsMouse ? 0.18 : 0
                }
                // Unity 7.4.5 menu entries are indicator labels
                // (PanelIndicatorEntryView, padding 6): same font, centring
                // and Ambiance outline as the clock.
                Text {
                    id: label
                    objectName: "unityMenuLabel"
                    x: 6
                    y: Math.floor((parent.height - height) / 2)
                    text: surface.displayMenuLabel(menuLabel.modelData.label)
                    color: menuLabel.modelData.enabled ? "#dfdbd2" : "#807d78"
                    font: surface.nativeLabelFont
                    Repeater {
                        model: [{dx:1,dy:0},{dx:-1,dy:0},{dx:0,dy:1},{dx:0,dy:-1}]
                        Text {
                            required property var modelData
                            objectName: "unityLabelOutline"
                            z: -1
                            x: modelData.dx
                            y: modelData.dy
                            text: label.text
                            font: label.font
                            renderType: label.renderType
                            color: "#333333"
                        }
                    }
                }
                Accessible.role: Accessible.MenuItem
                Accessible.name: text
                Accessible.onPressAction: openDropdown()
                function openDropdown() {
                    if (!unityMenuPopup || !surface.activeRow || !modelData.enabled) return false
                    const pos=mapToItem(surface,0,0)
                    return unityMenuPopup.openAt(surface.activeRow.key,modelData.id,Math.round(pos.x))
                }
                MouseArea {
                    id: menuMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    enabled: !!unityMenuPopup && menuLabel.modelData.enabled
                    onClicked: menuLabel.openDropdown()
                }
            }
        }
    }
    function fixtureMenuPoint(pid,label) {
        if (!activeRow || activeRow.pid!==pid || pid<=0) return ""
        for (let i=0;i<menuLabels.count;i++) {
            const d=menuLabels.itemAt(i)
            if (d && d.text===label) {
                const p=d.mapToItem(surface,d.width/2,d.height/2)
                return JSON.stringify({x:Math.round(p.x),y:Math.round(p.y)})
            }
        }
        return ""
    }
    function menuEvidence() {
        const labels=[]
        for (let i=0;i<menuLabels.count;i++) {
            const item=menuLabels.itemAt(i)
            if (item) labels.push(item.text)
        }
        return JSON.stringify({labels:labels,visible:surface.menuVisible,title:surface.titleText,
            menuX:Math.round(surface.menuSlot.x),controls:surface.controlsVisible})
    }
    controlsAvailable: !!activeRow && activeRow.maximized
    canClose: !!activeRow && activeRow.closable
    canMinimize: !!activeRow && activeRow.minimizable
    canRestore: !!activeRow && activeRow.maximizable
    onControlRequested: action => {
        if (activeRow && activeRow.maximized) unityWindowBackend.request(activeRow.key,action)
    }
    // Historical Unity 7.4.5 (panel/PanelMenuView.cpp OnMaximizedGrabMove): the
    // panel is the titlebar of the active maximized window. A primary-button drag
    // that begins on the non-interactive title area starts the real move once it
    // leaves the panel. KWin then performs its native pointer-anchored move and
    // restores the window from its own restore geometry; the shell never sets
    // window geometry or moves the pointer.
    readonly property bool panelDragReady: !!unityWindowBackend && unityWindowBackend.panelDragAvailable &&
        !!activeRow && activeRow.maximized && !activeRow.fullscreen && activeRow.movable
    function panelDragBounds() {
        // Window controls, menu entries (enabled or disabled), indicators, tray,
        // clock and session menu are never part of the drag area.
        let left=0
        if (surface.controlsVisible)
            left=Math.max(left,surface.controlsItem.x+surface.controlsItem.width+4)
        if (surface.menuVisible)
            left=Math.max(left,surface.menuSlot.x+menuRow.width)
        return {left:left,right:surface.indicatorArea.x-8}
    }
    function panelDragEligibleAt(x,y) {
        if (!panelDragReady || y<0 || y>=surface.height) return false
        const b=panelDragBounds()
        return x>=b.left && x<b.right
    }
    MouseArea {
        id: panelDrag
        anchors.fill: parent
        z: -1 // below every interactive panel control
        acceptedButtons: Qt.LeftButton
        preventStealing: true
        property bool suspended: false
        property int targetKey: -1
        property point origin: Qt.point(0,0)
        property bool grabbing: false
        // MouseArea.enabled only filters events; it keeps the grab and pressed
        // state. KWin takes the pointer once the move starts, so this surface
        // never sees the release: hiding the item is what drops the grab and
        // resets pressed, or every later press would be ignored.
        visible: !suspended
        enabled: surface.panelDragReady || targetKey>=0
        cursorShape: grabbing ? Qt.SizeAllCursor : Qt.ArrowCursor
        function reset() {
            targetKey=-1
            grabbing=false
        }
        // Drop the client-side grab and pressed state; the compositor's implicit
        // grab is independent and ends with the physical button release.
        function release() {
            reset()
            suspended=true
            Qt.callLater(()=>{ panelDrag.suspended=false })
        }
        onPressed: mouse => {
            if (!surface.panelDragEligibleAt(mouse.x,mouse.y)) {
                mouse.accepted=false
                return
            }
            targetKey=surface.activeRow.key
            origin=Qt.point(mouse.x,mouse.y)
        }
        onPositionChanged: mouse => {
            if (targetKey<0) return
            const threshold=Application.styleHints.startDragDistance
            if (!grabbing && Math.abs(mouse.x-origin.x)<threshold && Math.abs(mouse.y-origin.y)<threshold) return
            grabbing=true
            if (mouse.x>=0 && mouse.x<surface.width && mouse.y>=0 && mouse.y<surface.height) return
            const row=surface.activeRow
            if (!row || row.key!==targetKey || !surface.panelDragReady) {
                console.info("UNITYQT_PANEL_DRAG_CANCELLED target-changed")
                release()
                return
            }
            unityWindowBackend.beginPanelMove(targetKey)
            release()
        }
        onReleased: reset()
        onCanceled: reset()
    }
    function fixturePanelDragPoint() {
        if (!panelDragReady) return ""
        const b=panelDragBounds()
        if (b.right-b.left<24) return ""
        const p=mapToItem(surface,Math.round((b.left+b.right)/2),Math.round(surface.height/2))
        return JSON.stringify({x:Math.round(p.x),y:Math.round(p.y),left:Math.round(b.left),right:Math.round(b.right)})
    }
    function panelDragEvidence() {
        const b=panelDragBounds()
        return JSON.stringify({ready:panelDragReady,available:!!unityWindowBackend && unityWindowBackend.panelDragAvailable,
            left:Math.round(b.left),right:Math.round(b.right),pressed:panelDrag.pressed,
            armed:panelDrag.targetKey>=0,suspended:panelDrag.suspended})
    }
    function taskEvidence() {
        const row=fixtureRow()
        return JSON.stringify({present:!!row,active:!!row && row.active,
            maximized:!!row && row.maximized,minimized:!!row && row.minimized,
            title:surface.titleText,controls:surface.controlsAvailable,
            controlsVisible:surface.controlsVisible,controlsReady:surface.controlsReady})
    }
    function fixtureAction(action) {
        const row=activeRow
        if (!row || row.caption!=="UnityQt Reload Fixture" || !row.maximized ||
            !controlsVisible || !controlsReady) return false
        if ((action==="minimize" && canMinimize) || (action==="restore" && canRestore)) {
            requestControl(action)
            return true
        }
        return false
    }
}
