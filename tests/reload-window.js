// Read-only compositor evidence: the same fixture window must survive the shell restart.
(function () {
    var list=[];
    for (var w of workspace.windowList()) {
        if (w.caption !== "UnityPlasma Preview Test") continue;
        list.push({pid:w.pid, id:String(w.internalId), caption:w.caption,
                   x:w.x, y:w.y, w:w.width, h:w.height,
                   output:w.output ? w.output.name : ""});
    }
    console.log("UNITY_RELOAD_WINDOW "+JSON.stringify(list));
})();
