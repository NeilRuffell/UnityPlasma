#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
root="$PWD"
mkdir -p evidence sandbox
embedded=0
if [[ $# -eq 1 ]]; then
    dir="$(realpath -m "$1")"
    [[ "$dir" == "$root/evidence/"* && ! -e "$dir" ]]
    mkdir "$dir"
    embedded=1
elif [[ $# -eq 0 ]]; then
    dir="$(mktemp -d "$root/evidence/native-XXXXXXXX")"
else
    exit 2
fi
archive="$HOME/unityplasma-${dir##*/}.zip"
sandbox="$(mktemp -d "$root/sandbox/native-XXXXXXXX")"
finish() {
    status=$?
    trap - EXIT
    printf '%s\n' "$status" > "$dir/exit-status.txt"
    if [[ "$embedded" == 1 ]]; then exit "$status"; fi
    python3 - "$dir" "$archive" <<'PY'
import pathlib, sys, zipfile
root = pathlib.Path(sys.argv[1])
with zipfile.ZipFile(sys.argv[2], "x", compression=zipfile.ZIP_DEFLATED) as z:
    for p in sorted(root.rglob("*")):
        if p.is_file():
            z.write(p, p.relative_to(root))
PY
    printf '\nEvidence: %s\n' "$archive"
    exit "$status"
}
trap finish EXIT
{ git rev-parse HEAD; git status --short; dpkg-query -W plasma-workspace kwin-wayland; } > "$dir/environment.txt"
result=0
if [[ "$embedded" == 0 ]]; then
    python3 tools/export-panel-reference.py "$dir/reference" > "$dir/reference-export.log" 2>&1 || result=1
fi
export UNITY_EVIDENCE="$dir"
export UNITY_HOST_BUS="${DBUS_SESSION_BUS_ADDRESS:-}"
export XDG_CONFIG_HOME="$sandbox/config" XDG_DATA_HOME="$sandbox/data" XDG_CACHE_HOME="$sandbox/cache" XDG_STATE_HOME="$sandbox/state"
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME" "$XDG_STATE_HOME"
if [[ -n "${UNITY_PREVIEW_FONT_DIR:-}" ]]; then
    [[ "${UNITY_PREVIEW:-}" == 1 && -f "$UNITY_PREVIEW_FONT_DIR/fonts.conf" ]]
    export FONTCONFIG_FILE="$UNITY_PREVIEW_FONT_DIR/fonts.conf"
    # Only these disposable descendants use the historical font configuration.
    export QT_QPA_PLATFORMTHEME=kde
    env QT_QPA_PLATFORM=offscreen QT_QPA_PLATFORMTHEME= \
        "$root/build/font-probe" --prepare "$UNITY_PREVIEW_FONT_DIR" \
        > "$dir/font-defaults.ini" 2> "$dir/font-prepare.log"
    # Serialize using this host's Qt QFont rather than hard-coded Qt5 fields.
    cat "$dir/font-defaults.ini" > "$XDG_CONFIG_HOME/kdeglobals"
elif [[ "${UNITY_PREVIEW:-}" == 1 ]]; then
    # Fresh disposable session only. No existing preference is replaced.
    env QT_QPA_PLATFORM=offscreen QT_QPA_PLATFORMTHEME= \
        "$root/build/font-probe" --installed-defaults \
        > "$dir/installed-font-defaults.ini" 2> "$dir/installed-font-defaults.log"
    if [[ -s "$dir/installed-font-defaults.ini" && ! -e "$XDG_CONFIG_HOME/kdeglobals" ]]; then
        cp "$dir/installed-font-defaults.ini" "$XDG_CONFIG_HOME/kdeglobals"
    fi
fi
mkdir -p "$sandbox/desktop"
printf 'XDG_DESKTOP_DIR="%s"\n' "$sandbox/desktop" > "$XDG_CONFIG_HOME/user-dirs.dirs"
export UNITY_STAGE="$XDG_DATA_HOME/plasma/plasmoids/org.unityplasma.panel"
mkdir -p "$(dirname "$UNITY_STAGE")"
python3 tools/stage-panel.py "$UNITY_STAGE" > "$dir/stage-panel.log" 2>&1
python3 tools/stage-window-art.py "$UNITY_STAGE" "$dir/window-art" > "$dir/window-art.log" 2>&1
# Optionally stage a second dedicated containment from the same launcher fixture package.
if [[ -n "${UNITY_LAUNCHER_PACKAGE:-}" ]]; then
    export UNITY_LAUNCHER_STAGE="$XDG_DATA_HOME/plasma/plasmoids/org.unityplasma.launcher"
    cp -a "$UNITY_LAUNCHER_PACKAGE" "$UNITY_LAUNCHER_STAGE"
    python3 - "$UNITY_LAUNCHER_STAGE/contents/ui/main.qml" <<'PYLAUNCH'
import pathlib,sys
p=pathlib.Path(sys.argv[1])
s=p.read_text().replace("    // Launcher qualification hook", """    Timer {
        interval: 1500; running: true; repeat: true
        onTriggered: {
            if (surface.width < 60 || surface.width > 68 || surface.height < 400 || !surface.dashReady || !surface.allTilesReady) return
            surface.grabToImage(function(result) {
                var path = decodeURIComponent(Qt.resolvedUrl("native-launcher.png").toString().replace(/^file:\\/\\//, ""))
                var ok = result.saveToFile(path)
                console.info("UNITY_LAUNCHER_CAPTURE", ok, surface.width, surface.height)
                if (ok) running = false
            })
        }
    }""")
if "UNITY_LAUNCHER_CAPTURE" not in s: raise SystemExit("Launcher hook missing")
import os
if os.environ.get("UNITY_OUTPUT_PROBE"):
    s=s.replace("    // Output qualification hook",pathlib.Path("tests/output-launcher-hook.qml.txt").read_text())
    if "UNITY_OUTPUT_FRAME" not in s: raise SystemExit("Missing output launcher hook")
if os.environ.get("UNITY_PIN_PROBE"):
    s=s.replace("// Pin configuration qualification hook",
        'pinDesktopIds: ({files:"org.unityplasma.windowprobe.desktop"})')
    s=s.replace("    // Pin qualification hook",pathlib.Path("tests/pin-hook.qml.txt").read_text())
    if "UNITY_PIN_STATE" not in s: raise SystemExit("Pin hook missing")
if os.environ.get("UNITY_DASH_PROBE"):
    s=s.replace("    // Dash qualification hook",pathlib.Path("tests/dash-hook.qml.txt").read_text())
    if "UNITY_DASH_STATE" not in s: raise SystemExit("Dash hook missing")
if os.environ.get("UNITY_GROUP_PROBE"):
    s=s.replace("    // Group qualification hook",pathlib.Path("tests/group-hook.qml.txt").read_text())
    if "UNITY_GROUP_STATE" not in s: raise SystemExit("Group hook missing")
if os.environ.get("UNITY_TASK_PROBE"):
    s=s.replace("    // Task qualification hook",pathlib.Path("tests/task-hook.qml.txt").read_text())
    if "UNITY_TASK_STATE" not in s: raise SystemExit("Task hook missing")
p.write_text(s)
PYLAUNCH
fi
# Never dispatch native session actions in a nested qualification.
# Replace the entire native adapter, not just a flag. Capability reads are
# retained; the staged adapter has no actual action calls.
python3 - "$UNITY_STAGE/contents/ui/SessionBackend.qml" <<'PYSESSION'
import pathlib,sys
p=pathlib.Path(sys.argv[1])
s=p.read_text()
start=s.index("    function dispatch(action) {")
end=s.index("    // End native dispatch",start)
s=s[:start]+"""    function dispatch(action) {
        if (!allowed(action)) return false
        console.info("UNITY_SESSION_INTERCEPTED",action)
        return true
    }
"""+s[end:]
p.write_text(s)
PYSESSION
cp "$UNITY_STAGE/contents/ui/SessionBackend.qml" "$dir/staged-session-backend.qml"
# Add the capture hook only to the disposable staged copy. Shared paint source is unchanged.
python3 - "$UNITY_STAGE/contents/ui/main.qml" <<'PY'
import pathlib,sys
p=pathlib.Path(sys.argv[1])
s=p.read_text()
s=s.replace("    // Native qualification hook", """
    Timer {
        interval: 1500; running: true; repeat: true
        onTriggered: {
            if (surface.width < 100 || surface.height < 10) return
            surface.grabToImage(function(result) {
                var path = decodeURIComponent(Qt.resolvedUrl("native-panel.png").toString().replace(/^file:\\/\\//, ""))
                var ok = result.saveToFile(path)
                console.info("UNITY_NATIVE_CAPTURE", ok, surface.width, surface.height)
                if (ok && surface.useSystemFonts) {
                    var base = Application.font
                    var title = surface.renderedTitleFont
                    var clock = surface.renderedClockFont
                    // Native family; Unity 7.4.5 sizes (title Ubuntu Bold 11, clock Ubuntu 11).
                    var sizes = Math.abs(title.pointSize-surface.titlePointSize)<0.01 &&
                        Math.abs(clock.pointSize-surface.labelPointSize)<0.01 && !clock.bold
                    console.info("UNITY_NATIVE_FONT_POLICY",
                        title.family === base.family && clock.family === base.family && title.bold && sizes,
                        JSON.stringify({family:base.family,pointSize:base.pointSize,pixelSize:base.pixelSize,
                            titleFamily:title.family,titlePointSize:title.pointSize,clockFamily:clock.family,clockPointSize:clock.pointSize}))
                }
                if (ok) running = false
            })
        }
    }""")
if "UNITY_NATIVE_CAPTURE" not in s:
    raise SystemExit("Native capture hook could not be staged")
import os
if os.environ.get("UNITY_WINDOW_PROBE"):
    s=s.replace("    // Window qualification hook", """    Timer {
        interval: 150
        repeat: true
        running: true
        property int phase: 0
        property bool pending: false
        onTriggered: {
            if (pending || phase >= 4 || surface.width < 100 || surface.height < 10) return
            var title = windowTracker.activeTitle
            var max = windowTracker.activeMaximized
            var name = ""
            if (phase === 0 && title === "UnityPlasma Window A" && !max) name = "window-a"
            if (phase === 1 && title === "UnityPlasma Window B" && !max) name = "window-b"
            if (phase === 2 && title === "UnityPlasma Window B" && max) name = "window-maximized"
            if (phase === 3 && !windowTracker.hasActiveWindow && title === "Ubuntu Desktop") name = "window-closed"
            if (!name) return
            if (surface.titleText !== title) return
            pending = true
            var started = surface.grabToImage(function(result) {
                var path = decodeURIComponent(Qt.resolvedUrl(name + ".png").toString().replace(/^file:\\/\\//, ""))
                var ok = result.saveToFile(path)
                console.info("UNITY_WINDOW_STATE", name, ok)
                if (ok) phase += 1
                pending = false
            })
            if (!started) pending = false
        }
    }""")
    if "UNITY_WINDOW_STATE" not in s: raise SystemExit("Missing window capture hook")
if os.environ.get("UNITY_OUTPUT_PROBE"):
    s=s.replace("    // Output qualification hook",pathlib.Path("tests/output-panel-hook.qml.txt").read_text())
    if "UNITY_OUTPUT_FRAME" not in s: raise SystemExit("Missing output panel hook")
if os.environ.get("UNITY_SESSION_PROBE"):
    s=s.replace("    // Session qualification hook",pathlib.Path("tests/session-hook.qml.txt").read_text())
    if "UNITY_SESSION_STATE" not in s: raise SystemExit("Missing session hook")
if os.environ.get("UNITY_INDICATOR_PROBE"):
    s=s.replace("    // Indicator qualification hook",pathlib.Path("tests/indicator-hook.qml.txt").read_text())
    if "UNITY_INDICATOR_CAPTURE" not in s: raise SystemExit("Missing indicator hook")
if os.environ.get("UNITY_MENU_PROBE"):
    s=s.replace("property bool forceMenu: false","property bool forceMenu: true")
    s=s.replace("    // Menu qualification hook",pathlib.Path("tests/menu-hook.qml.txt").read_text())
    if "UNITY_MENU_STATE" not in s: raise SystemExit("Missing menu hook")
if os.environ.get("UNITY_CONTROL_PROBE"):
    s=s.replace("id: surface\n        anchors.fill", "id: surface\n        forceControls: true\n        anchors.fill")
    hook=(pathlib.Path("tests/control-hook.qml.txt")).read_text()
    s=s.replace("    // Control qualification hook",hook)
    if "UNITY_CONTROL_STATE" not in s or "forceControls: true" not in s:
        raise SystemExit("Missing controls hook")
p.write_text(s)
PY
cp "$UNITY_STAGE/contents/ui/main.qml" "$dir/staged-main.qml"
if [[ "${UNITY_LOGIN_SHELL_GATE:-}" == 1 ]]; then
    [[ -n "${UNITY_OUTPUT_PROBE:-}" && -n "${UNITY_LAUNCHER_STAGE:-}" ]]
    shell="$XDG_DATA_HOME/plasma/shells/org.unityplasma.desktop"
    mkdir -p "$(dirname "$shell")"
    cp -a "$root/session/shell" "$shell"
    export PLASMA_DEFAULT_SHELL=org.unityplasma.desktop
    # Test the environment selector used by the future login session. Do not
    # set ShellPackage in plasmashellrc or override any system/user settings.
    printf '%s\n' "$PLASMA_DEFAULT_SHELL" > "$dir/login-shell-selector.txt"
    cp "$shell/metadata.json" "$dir/login-shell-metadata.json"
fi
if [[ "${UNITY_NAMESPACE_GATE:-}" == 1 ]]; then
    [[ "${UNITY_RELOAD_GATE:-}" == 1 && -f "$UNITY_CONFIG_INIT_LIB" ]]
    mkdir "$dir/namespace"
    # Model an existing migrated Plasma 6 profile, not a Plasma 5 profile.
    # KDE's floating-panel migration writes floating=0 when the key is absent.
    # Use explicit opposite values so any Unity floating-setting write is
    # still caught by the unchanged byte-for-byte comparison.
    cp "$root/tests/namespace-stock-profile.ini" "$XDG_CONFIG_HOME/plasmashellrc"
    cp "$XDG_CONFIG_HOME/plasmashellrc" "$dir/namespace/stock-before.ini"
    python3 - "$root" <<'PY'
import os,pathlib,sys
data=pathlib.Path(os.environ["XDG_DATA_HOME"])
apps=data/"applications"
apps.mkdir(parents=True,exist_ok=True)
script=pathlib.Path(sys.argv[1])/"tests/config-environment-fixture.py"
target=pathlib.Path(os.environ["UNITY_EVIDENCE"])/"namespace/launched-environment.json"
def quote(p):
    return '"'+str(p).replace("\\","\\\\").replace('"','\\"').replace("%","%%")+'"'
(apps/"org.unityplasma.configfixture.desktop").write_text(
    "[Desktop Entry]\nType=Application\nName=UnityPlasma Config Environment Fixture\n"
    "Icon=utilities-terminal\nCategories=Utility;\nStartupNotify=false\nExec=/usr/bin/python3 "
    +quote(script)+" "+quote(target)+"\n")
PY
fi
unset SESSION_MANAGER
# Fresh private session bus; host Wayland connection remains available to nested KWin.
dbus-run-session -- bash tools/nested-session.sh > "$dir/nested-session.log" 2>&1 || result=1
exit "$result"
