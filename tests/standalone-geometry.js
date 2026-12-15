// Read-only independent KWin evidence for actual standalone layer surfaces.
(function () {
    function rect(r) { return {x:r.x,y:r.y,w:r.width,h:r.height}; }
    var screens=[], docks=[];
    for (var s of workspace.screens) {
        var g=rect(s.geometry);
        g.name=s.name;
        g.scale=s.devicePixelRatio;
        g.workarea=rect(workspace.clientArea(KWin.MaximizeArea,s,workspace.currentDesktopForScreen(s)));
        screens.push(g);
    }
    for (var w of workspace.windowList()) {
        if (!w.dock) continue;
        docks.push({name:w.output ? w.output.name : "",pid:w.pid,
                    x:w.x,y:w.y,w:w.width,h:w.height});
    }
    console.log("UNITYQT_GEOMETRY "+JSON.stringify({screens:screens,docks:docks}));
})();
