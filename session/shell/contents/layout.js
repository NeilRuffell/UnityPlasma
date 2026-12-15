// Initial shell-specific layout. Never remove a stock Plasma panel.
// The native shell invokes this on an empty UnityPlasma configuration.
(function () {
    if (knownPanelTypes.indexOf("org.unityplasma.panel") < 0 ||
        knownPanelTypes.indexOf("org.unityplasma.launcher") < 0)
        throw new Error("UnityPlasma containment packages unavailable");
    if (screenCount < 1)
        throw new Error("No available screens");
    var existing = panels();
    function ensure(type, screen, edge, thickness) {
        for (var j = 0; j < existing.length; ++j) {
            if (existing[j].type === type && existing[j].screen === screen)
                return existing[j];
        }
        var p = new Panel(type);
        p.screen = screen;
        p.location = edge;
        p.height = thickness;
        p.lengthMode = "fill";
        p.hiding = "none";
        p.floating = false;
        if (type === "org.unityplasma.panel") {
            var menu = p.addWidget("org.kde.plasma.appmenu");
            if (!menu) throw new Error("Native global menu unavailable");
            menu.currentConfigGroup = ["General"];
            menu.writeConfig("compactView", false);
            menu.reloadConfig();
            // One stock tray on the first screen for this initial candidate.
            if (screen === 0 && !p.addWidget("org.kde.plasma.systemtray"))
                throw new Error("Native system tray unavailable");
        }
        return p;
    }
    for (var i = 0; i < screenCount; ++i) {
        var top = ensure("org.unityplasma.panel", i, "top", 24);
        var left = ensure("org.unityplasma.launcher", i, "left", 64);
        print("UNITY_LOGIN_LAYOUT " + JSON.stringify({screen:i,panel:top.id,launcher:left.id}));
    }
})();
