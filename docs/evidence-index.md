// Read-only independent KWin evidence for actual standalone layer surfaces.
(function () {
    function rect(r) { return {x:r.x,y:r.y,w:r.width,h:r.height}; }
    var screens=[], docks=[], fixtures=[];
    for (var s of workspace.screens) {
        var g=rect(s.geometry);
        g.name=s.name;
        g.scale=s.devicePixelRatio;
        g.workarea=rect(workspace.clientArea(KWin.MaximizeArea,s,workspace.currentDesktopForScreen(s)));
        screens.push(g);
    }
    for (var w of workspace.windowList()) {
        if (w.caption === "UnityQt Reload Fixture")
            fixtures.push({pid:w.pid,id:String(w.internalId),caption:w.caption,
                name:w.output ? w.output.name : "",x:w.x,y:w.y,w:w.width,h:w.height,
                normal:w.normalWindow,maximizeMode:Number(w.maximizeMode)});
        if (!w.dock) continue;
        docks.push({name:w.output ? w.output.name : "",pid:w.pid,
                    x:w.x,y:w.y,w:w.width,h:w.height});
    }
    console.log("UNITYQT_GEOMETRY "+JSON.stringify({screens:screens,docks:docks,fixtures:fixtures}));
})();

[Standalone restart pass and live task candidate](standalone-architecture.md).

[Task backend failure and direct wire protocol candidate](standalone-architecture.md).

[Direct protocol build and authorization failure](standalone-architecture.md).

[Direct protocol pass and independent Dash candidate](standalone-architecture.md).

[Standalone Dash pass and desktop background candidate](standalone-architecture.md).

[Independent desktop pass and direct global menu candidate](standalone-architecture.md).

[Standalone menu export failure and registrar discovery correction](standalone-architecture.md).

[Direct global menu pass and standalone tray candidate](standalone-architecture.md).

[Tray registration failure and corrective candidate](standalone-architecture.md).

[Standalone tray registration, rendering and removal pass; primary action candidate](standalone-architecture.md).

[Standalone tray primary activation pass and signal-driven refresh candidate](standalone-architecture.md).

[Standalone tray signal-driven update pass and global-menu signal candidate](standalone-architecture.md).

[Hybrid global menu refresh pass and independent dropdown candidate](standalone-architecture.md).

[Dropdown geometry failure and combined interaction candidate](standalone-architecture.md).

[Full-height menu interaction pass and cascading submenu candidate](standalone-architecture.md).

[Cascade gate blocked by nested output drift, diagnostic retry](standalone-architecture.md).

[Operator-directed native controls correction](standalone-architecture.md).

[Native controls build pass, blocked startup and fixed virtual-output retry](standalone-architecture.md).

[Virtual output startup pass, scale reset and guarded native display configuration](standalone-architecture.md).

[KScreen mutation failure and private KWin output configuration seed](standalone-architecture.md).

[Native application controls full pass and native tray controls candidate](standalone-architecture.md).

[Native tray qualification and window-art staging defect; native session menu candidate](standalone-architecture.md).

[Session controls and original window-art full pass; separate release runtime candidate](standalone-architecture.md).
