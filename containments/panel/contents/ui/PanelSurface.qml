import QtQuick
import QtQuick.Window

Item {
    id: root
    implicitWidth: 1366
    implicitHeight: 24
    // Single source of truth for every top-panel indicator, tray and session
    // icon, in device-independent pixels. Unity 7.4.5
    // panel/PanelIndicatorEntryView.cpp (Refresh) requests
    // RawPixel(22).CP(dpi_scale) from the icon theme for every indicator entry,
    // including application indicators (StatusNotifierItems), with aspect
    // preserved. Hit areas, spacing and the 24 px panel height do not depend on
    // it. See docs/panel-icon-size.md.
    property int panelIconSize: 22
    // The generated physical strip combines gradient and frame into one texture,
    // avoiding separate Rectangle geometry snapping in the software scene graph.
    readonly property int physicalHeight: Math.max(1, Math.min(192, Math.round(height * root.Screen.devicePixelRatio)))
    Image {
        anchors.fill: parent
        source: "generated/panel-" + root.physicalHeight + ".png"
        fillMode: Image.Stretch
        smooth: false
        mipmap: false
        asynchronous: false
    }
    // Standalone historical fixture retains its pinned font trial.
    // Native shell text follows the current application font.
    property bool useSystemFonts: false
    // Unity 7.4.5 title: decoration title_font, Xenial titlebar-font
    // 'Ubuntu Bold 11' (ubuntu-settings 15.10.8). Native family retained;
    // size and weight are Unity's. See docs/clock-typography.md.
    readonly property real titlePointSize: 11
    readonly property font nativeTitleFont: Qt.font({family: Application.font.family,
        pointSize: titlePointSize, weight: Font.Bold, italic: false})
    // Unity 7.4.5 indicator and menu labels (clock, global menu): Xenial
    // "Ubuntu 11" regular (ubuntu-settings 15.10.8 font-name); native family
    // preference retained.
    readonly property real labelPointSize: 11
    readonly property font nativeLabelFont: Qt.font({family: Application.font.family,
        pointSize: labelPointSize, weight: Font.Normal, italic: false})
    readonly property font renderedTitleFont: titleLabel.font
    readonly property font renderedClockFont: clockLabel.font
    property string titleText: "Ubuntu Desktop"
    property bool titleActive: true
    // Keep deterministic fixture text unless the native containment enables time.
    property bool liveIndicators: false
    property bool trayAttached: false
    property bool sessionEnabled: false
    readonly property var sessionControl: sessionLoader.item
    property date clockNow: new Date()
    readonly property string clockText: liveIndicators ? Qt.formatTime(clockNow,"HH:mm") : "12:34"
    property alias traySlot: trayHost
    property alias indicatorSlot: nativeIndicatorsHost
    property alias clockSlot: clockLabel
    property bool standaloneIndicatorsAttached: false
    property alias sessionSlot: standaloneSessionHost
    property bool standaloneSessionAttached: false
    Timer {
        interval: 1000
        repeat: true
        running: root.liveIndicators
        triggeredOnStart: true
        onTriggered: root.clockNow = new Date()
    }
    property bool controlsAvailable: false
    property bool canClose: false
    property bool canMinimize: false
    property bool canRestore: false
    property bool forceControls: false // diagnostic only; false in installed containment
    property bool externalHover: false
    readonly property bool pointerOverPanel: panelHover.hovered
    property bool menuVisible: false
    property alias menuSlot: menuHost
    // UnityQt persistent global menu (operator direction, intentional departure
    // from Unity 7 hover reveal). Off for the historical fixtures and the Plasma
    // containment. When on: a non-maximized active window shows the title
    // (application name) with its menus immediately to the right, starting from
    // the title's rendered width; a maximized active window shows the window
    // controls permanently with its menus at their existing position.
    // See docs/persistent-global-menu.md.
    property bool persistentMenus: false
    // Rendered width of the hosted menu entries, used to share a constrained
    // panel between the title and the menus.
    property real menuContentWidth: 0
    // Distance from the title's rendered right edge to the menu host; equals
    // the existing distance from the window controls to the menu host.
    readonly property int menuTitleGap: 4
    // Interactive regions exposed so the standalone panel can exclude them
    // from the maximized-window drag area.
    readonly property alias controlsItem: controlsLoader
    readonly property alias titleItem: titleGroup
    readonly property alias indicatorArea: indicatorRow
    readonly property bool controlsVisible: controlsAvailable && (panelHover.hovered || externalHover || forceControls || menuVisible || persistentMenus)
    readonly property bool controlsReady: controlsLoader.status === Loader.Ready
        && controlsLoader.item !== null && controlsLoader.item.artworkReady
    signal controlRequested(string action)
    function requestControl(action) {
        if (!controlsVisible || !controlsReady) return
        if ((action === "close" && canClose) || (action === "minimize" && canMinimize)
            || (action === "restore" && canRestore)) controlRequested(action)
    }
    HoverHandler { id: panelHover }
    Loader {
        id: controlsLoader
        active: root.controlsVisible
        source: active ? "WindowControls.qml" : ""
        x: 4
        anchors.verticalCenter: parent.verticalCenter
    }
    Binding { target: controlsLoader.item; property: "canClose"; value: root.canClose; when: controlsLoader.status === Loader.Ready }
    Binding { target: controlsLoader.item; property: "canMinimize"; value: root.canMinimize; when: controlsLoader.status === Loader.Ready }
    Binding { target: controlsLoader.item; property: "canRestore"; value: root.canRestore; when: controlsLoader.status === Loader.Ready }
    Connections {
        target: controlsLoader.item
        function onActivated(action) { root.requestControl(action) }
    }
    // Fractional width is the selected development candidate; retain baseline
    // and experimental alternatives for controlled fixture comparisons.
    property string typographyMode: "fractional-x"
    readonly property bool alignedTitle: typographyMode !== "baseline"
    readonly property bool largeFontTrial: !useSystemFonts && typographyMode === "fractional-44"
    readonly property real titleDpr: Math.max(1, root.Screen.devicePixelRatio)
    readonly property real titleScaleX: useSystemFonts ? 1 : largeFontTrial ? 1/3 :
        (typographyMode === "fractional-x" || typographyMode === "fractional-qt" ? 44/45 : 1)
    readonly property real titleScaleY: largeFontTrial ? 1/3 : 1
    // Space between the title start and the indicators. With persistent menus
    // the title yields to the menus' rendered width, but keeps at least a third
    // of that space; the menus are clipped beyond it.
    readonly property real titleAvailable: Math.max(0, indicatorRow.x - titleGroup.x - 8)
    readonly property real titleLimit: root.persistentMenus && root.menuVisible ?
        Math.max(titleAvailable - menuTitleGap - menuContentWidth, titleAvailable / 3) : titleAvailable
    readonly property bool titleTruncated: titleLabel.implicitWidth * root.titleScaleX > titleGroup.width + 0.5
    readonly property bool menuFollowsTitle: root.persistentMenus && titleGroup.visible
    Item {
        id: titleGroup
        visible: !root.controlsVisible && (!root.menuVisible || root.persistentMenus)
        width: Math.min(titleLabel.implicitWidth * root.titleScaleX, root.titleLimit)
        clip: true
        height: titleLabel.implicitHeight * root.titleScaleY
        x: root.alignedTitle ? Math.round(6 * root.titleDpr) / root.titleDpr : 6
        y: root.alignedTitle ?
            Math.floor((root.height - Math.ceil(height)) * root.titleDpr / 2) / root.titleDpr :
            Math.floor((root.height-height)/2)
        Repeater {
            model: [{dx:1,dy:0},{dx:-1,dy:0},{dx:0,dy:1},{dx:0,dy:-1}]
            Text {
                required property var modelData
                x: modelData.dx
                y: modelData.dy
                text: titleLabel.text
                font: titleLabel.font
                renderType: titleLabel.renderType
                width: titleLabel.width
                elide: titleLabel.elide
                color: "#333333"
                transform: Scale { xScale: root.titleScaleX; yScale: root.titleScaleY }
            }
        }
        Text {
            id: titleLabel
            objectName: "titleLabel"
            text: root.titleText
            width: root.titleTruncated ? titleGroup.width / root.titleScaleX : implicitWidth
            elide: root.titleTruncated ? Text.ElideRight : Text.ElideNone
            font: root.useSystemFonts ? root.nativeTitleFont :
                Qt.font({family: "Ubuntu", pixelSize: root.largeFontTrial ? 44 : 15, bold: true})
            renderType: root.typographyMode === "fractional-qt" || root.largeFontTrial ?
                Text.QtRendering : Text.NativeRendering
            color: root.titleActive ? "#dfdbd2" : "#807d78"
            transform: Scale { xScale: root.titleScaleX; yScale: root.titleScaleY }
        }
    }
    // The stock appmenu applet is hosted here, not in a general widget layout.
    Item {
        id: menuHost
        x: root.controlsVisible ? 4 + 3*19 + 4 :
            root.menuFollowsTitle ? Math.ceil(titleGroup.x + titleGroup.width) + root.menuTitleGap : 4
        width: Math.max(0, indicatorRow.x-x-8)
        height: root.height
        visible: root.menuVisible
        clip: true
    }
    Row {
        id: indicatorRow
        anchors.right: parent.right
        anchors.rightMargin: 9
        anchors.verticalCenter: parent.verticalCenter
        spacing: root.liveIndicators ? 3 : 12
        // Stock tray, not a manually fabricated list of status icons.
        Item {
            id: trayHost
            visible: root.liveIndicators && root.trayAttached
            width: visible ? Math.min(224, Math.max(0, root.width * .30)) : 0
            height: root.height
            clip: true
        }
        Repeater {
            model: root.liveIndicators ? [] : ["◉", "▰", "◖))"]
            Text {
                required property string modelData
                text: modelData
                color: "#dfdbd2"
                font.family: "Ubuntu"
                font.pixelSize: 13
            }
        }
        Item {
            id: nativeIndicatorsHost
            visible: root.liveIndicators && root.standaloneIndicatorsAttached
            width: 0
            height: root.height
        }
        // Unity 7.4.5 draws the clock as an indicator label
        // (PanelIndicatorEntryView::DrawEntryContent) in the Xenial default
        // font "Ubuntu 11": 11 pt, regular weight. The native family is kept;
        // size and weight are Unity's. Top at
        // floor((panel height - text height) / 2) in logical pixels, and the
        // Ambiance `.unity-panel` text-shadow, a 1 px #333 outline on four
        // sides as already used by the title. See docs/clock-typography.md.
        Text {
            id: clockLabel
            objectName: "unityClock"
            y: Math.floor((root.height - height) / 2)
            text: root.clockText
            color: "#dfdbd2"
            font: root.useSystemFonts ? root.nativeLabelFont :
                Qt.font({family: "Ubuntu", pixelSize: 13})
            Repeater {
                model: [{dx:1,dy:0},{dx:-1,dy:0},{dx:0,dy:1},{dx:0,dy:-1}]
                Text {
                    required property var modelData
                    objectName: "unityLabelOutline"
                    z: -1
                    x: modelData.dx
                    y: modelData.dy
                    text: clockLabel.text
                    font: clockLabel.font
                    renderType: clockLabel.renderType
                    color: "#333333"
                }
            }
        }
        Item {
            id: standaloneSessionHost
            visible: root.liveIndicators && root.standaloneSessionAttached
            width: visible ? 24 : 0
            height: root.height
        }
        Loader {
            id: sessionLoader
            active: root.liveIndicators && root.sessionEnabled
            visible: active
            width: active ? 24 : 0
            height: root.height
            source: active ? "SessionControls.qml" : ""
        }
        Binding { target: sessionLoader.item; property: "iconSize"; value: root.panelIconSize; when: sessionLoader.status === Loader.Ready }
        Text {
            // Preserve the original deterministic fixture glyph.
            visible: !root.liveIndicators
            text: "⏻"
            color: "#dfdbd2"
            font.family: "Ubuntu"
            font.pixelSize: 13
        }
    }
}
