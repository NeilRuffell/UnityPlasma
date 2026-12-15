// Read-only audit: the shell package must have created the layout itself.
(function () {
    var all = panels();
    if (screenCount !== 2 || all.length !== screenCount * 2)
        throw new Error("Unexpected panel count " + all.length + " for " + screenCount + " screens");
    for (var i = 0; i < screenCount; ++i) {
        var top = all.filter(function(p) {return p.type==="org.unityplasma.panel" && p.screen===i;});
        var left = all.filter(function(p) {return p.type==="org.unityplasma.launcher" && p.screen===i;});
        if (top.length!==1 || left.length!==1 || top[0].location!=="top" ||
            left[0].location!=="left" || top[0].height!==24 || left[0].height!==64)
            throw new Error("Unexpected Unity layout on screen " + i);
        print("UNITY_LOGIN_LAYOUT_AUDIT " + JSON.stringify({screen:i,panel:top[0].id,launcher:left[0].id}));
    }
})();
