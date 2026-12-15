// Read-only independent KWin evidence for actual standalone layer surfaces.
(function () {
    function rect(r) { return {x:r.x,y:r.y,w:r.width,h:r.height}; }
    var screens=[], docks=[], fixtures=[], desktops=[];
    var order=Array.from(workspace.stackingOrder);
    var fixtureIndex=order.findIndex(w=>w.caption==="UnityQt Reload Fixture");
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
        if (w.desktopWindow && !w.deleted) {
            var index=order.findIndex(item=>String(item.internalId)===String(w.internalId));
            desktops.push({name:w.output ? w.output.name : "",pid:w.pid,
                x:w.x,y:w.y,w:w.width,h:w.height,active:w.active,skipTaskbar:w.skipTaskbar,
                behindFixture:index>=0 && fixtureIndex>=0 && index<fixtureIndex});
        }
        if (!w.dock) continue;
        docks.push({name:w.output ? w.output.name : "",pid:w.pid,
                    x:w.x,y:w.y,w:w.width,h:w.height});
    }
    console.log("UNITYQT_GEOMETRY "+JSON.stringify({screens:screens,docks:docks,fixtures:fixtures,desktops:desktops}));
})();
