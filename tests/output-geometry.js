// Read-only geometry evidence. Loaded only in the private nested compositor.
(function() {
    function rect(r) { return {x:r.x,y:r.y,w:r.width,h:r.height}; }
    var screens=[];
    for (var s of workspace.screens) {
        var g=rect(s.geometry);
        g.name=s.name;
        g.scale=s.devicePixelRatio;
        screens.push(g);
    }
    var docks=[];
    for (var w of workspace.windowList()) {
        if (!w.dock) continue;
        docks.push({name:w.output ? w.output.name : "",caption:w.caption,
            resourceClass:w.resourceClass,x:w.x,y:w.y,w:w.width,h:w.height});
    }
    console.log("UNITY_KWIN_GEOMETRY "+JSON.stringify({screens:screens,docks:docks}));
})();
