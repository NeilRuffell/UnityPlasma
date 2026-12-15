import QtQuick
import QtQuick.Window

PanelSurface {
    id: surface
    useSystemFonts: true
    liveIndicators: true
    sessionEnabled: false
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
    titleText: activeRow ? activeRow.caption : "Ubuntu Desktop"
    readonly property var nativeMenus: unityMenuBackend && activeRow &&
        unityMenuBackend.windowKey===activeRow.key ? unityMenuBackend.menus : []
    menuVisible: nativeMenus.length>0
    Row {
        parent: surface.menuSlot
        height: parent.height
        spacing: 12
        Repeater {
            id: menuLabels
            model: surface.nativeMenus
            delegate: Text {
                required property var modelData
                anchors.verticalCenter: parent.verticalCenter
                text: modelData.label.replace(/_/g,"")
                color: modelData.enabled ? "#dfdbd2" : "#807d78"
                font: Application.font
            }
        }
    }
    function menuEvidence() {
        const labels=[]
        for (let i=0;i<menuLabels.count;i++) {
            const item=menuLabels.itemAt(i)
            if (item) labels.push(item.text)
        }
        return JSON.stringify({labels:labels,visible:surface.menuVisible,title:surface.titleText})
    }
    controlsAvailable: !!activeRow && activeRow.maximized
    canClose: !!activeRow && activeRow.closable
    canMinimize: !!activeRow && activeRow.minimizable
    canRestore: !!activeRow && activeRow.maximizable
    onControlRequested: action => {
        if (activeRow && activeRow.maximized) unityWindowBackend.request(activeRow.key,action)
    }
    function taskEvidence() {
        const row=fixtureRow()
        return JSON.stringify({present:!!row,active:!!row && row.active,
            maximized:!!row && row.maximized,minimized:!!row && row.minimized,
            title:surface.titleText,controls:surface.controlsAvailable})
    }
    function fixtureAction(action) {
        const row=activeRow
        return !!row && row.caption==="UnityQt Reload Fixture" && row.maximized &&
            unityWindowBackend.request(row.key,action)
    }
}
