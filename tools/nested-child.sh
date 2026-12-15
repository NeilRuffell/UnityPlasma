#!/usr/bin/env bash
set -euo pipefail
: "${UNITY_EVIDENCE:?}" "${UNITY_STAGE:?}" "${UNITY_HOST_BUS+x}"
[[ -n "${DBUS_SESSION_BUS_ADDRESS:-}" && "$DBUS_SESSION_BUS_ADDRESS" != "$UNITY_HOST_BUS" ]]
export QT_QPA_PLATFORM=wayland
if [[ -n "${UNITY_PREVIEW_FONT_DIR:-}" ]]; then
    [[ "${UNITY_PREVIEW:-}" == 1 ]]
    # Actual Qt Wayland client on the private bus, not just an offscreen match.
    rc=0
    timeout 15 "$PWD/build/font-probe" --verify "$UNITY_PREVIEW_FONT_DIR" > "$UNITY_EVIDENCE/font-wayland.log" 2>&1 || rc=$?
    printf '%s\n' "$rc" > "$UNITY_EVIDENCE/font-wayland-exit-status.txt"
    [[ "$rc" == 0 ]]
fi
if [[ -n "${UNITY_PIN_PROBE:-}" || -n "${UNITY_DASH_PROBE:-}" || -n "${UNITY_PREVIEW_PROBE:-}" ]]; then
    # Desktop entry and executable wrapper exist only in the private XDG tree.
    # Explicit environment prevents the fixture from connecting to host Wayland
    # even if the launcher delegates execution to a service.
    python3 - <<'PY'
import os,pathlib,shlex
data=pathlib.Path(os.environ["XDG_DATA_HOME"])
apps=data/"applications"
apps.mkdir(parents=True,exist_ok=True)
wrapper=data/"unity-pin-probe"
env={k:os.environ[k] for k in ("WAYLAND_DISPLAY","XDG_RUNTIME_DIR","DBUS_SESSION_BUS_ADDRESS","XDG_CONFIG_HOME","XDG_DATA_HOME","XDG_CACHE_HOME","XDG_STATE_HOME")}
if env["DBUS_SESSION_BUS_ADDRESS"]==os.environ["UNITY_HOST_BUS"]: raise SystemExit("Host bus")
args=["env","QT_QPA_PLATFORM=wayland"]+[k+"="+v for k,v in env.items()]
preview=bool(os.environ.get("UNITY_PREVIEW_PROBE"))
dash=bool(os.environ.get("UNITY_DASH_PROBE"))
if preview:
    args += ["QT_QPA_PLATFORMTHEME=kde",os.environ["UNITY_PREVIEW_PROBE"],"--preview"]
else:
    args += [os.environ["UNITY_DASH_PROBE" if dash else "UNITY_PIN_PROBE"],"--dash" if dash else "--pin"]
log=pathlib.Path(os.environ["UNITY_EVIDENCE"])/("preview-probe.log" if preview else "dash-probe.log" if dash else "pin-probe.log")
wrapper.write_text("#!/bin/sh\nexec "+shlex.join(args)+" >> "+shlex.quote(str(log))+" 2>&1\n")
wrapper.chmod(0o700)
# Desktop Exec quoting differs from shell quoting; escape the absolute path.
command='"'+str(wrapper).replace("\\","\\\\").replace('"','\\"').replace("%","%%")+'"'
(apps/("org.unityplasma.menuprobe.desktop" if preview else "org.unityplasma.windowprobe.desktop")).write_text(
    "[Desktop Entry]\nType=Application\nName="+("UnityPlasma Preview Test" if preview else "UnityPlasma Dash Fixture" if dash else "UnityPlasma Pin Fixture")+
    "\nIcon=utilities-terminal\nCategories=Utility;\nStartupNotify=false\nExec="+command+"\n")
PY
    kbuildsycoca6 --noincremental > "$UNITY_EVIDENCE/pin-sycoca.log" 2>&1
fi
shell_command=(plasmashell)
if [[ "${UNITY_NAMESPACE_GATE:-}" == 1 ]]; then
    kbuildsycoca6 --noincremental > "$UNITY_EVIDENCE/namespace/sycoca.log" 2>&1
    # Diagnostics are scoped to the disposable shell processes only.
    render_loop="${UNITY_NAMESPACE_RENDER_LOOP:-default}"
    printf '%s\n' "$render_loop" > "$UNITY_EVIDENCE/namespace/requested-render-loop.txt"
    shell_command=(env QSG_INFO=1 "LD_PRELOAD=$UNITY_CONFIG_INIT_LIB" UNITYPLASMA_CONFIG_INIT=1)
    case "$render_loop" in
        default) ;;
        basic) shell_command+=(QSG_RENDER_LOOP=basic) ;;
        *) echo "Invalid diagnostic render loop" >&2; exit 2 ;;
    esac
    shell_command+=(/usr/bin/plasmashell --no-respawn --shell-plugin org.unityplasma.desktop)
fi
"${shell_command[@]}" > "$UNITY_EVIDENCE/plasmashell.log" 2>&1 &
shell_pid=$!
trap 'kill "$shell_pid" 2>/dev/null || true; wait "$shell_pid" 2>/dev/null || true' EXIT
for ((i=0;i<30;i++)); do
    if gdbus call --session --dest org.kde.plasmashell --object-path /PlasmaShell --method org.freedesktop.DBus.Peer.Ping >/dev/null 2>&1; then
        break
    fi
    kill -0 "$shell_pid"
    sleep 1
done
# Allow initial layout startup to finish before adding the test containment.
sleep 4
if [[ -n "${UNITY_PREVIEW_WALLPAPER_SCRIPT:-}" ]]; then
    # The private bus was checked above; only the opt-in preview changes wallpaper.
    [[ "${UNITY_PREVIEW:-}" == 1 && -f "$UNITY_PREVIEW_WALLPAPER_SCRIPT" ]]
    timeout 15 gdbus call --session --dest org.kde.plasmashell --object-path /PlasmaShell --method org.kde.PlasmaShell.evaluateScript "$(cat "$UNITY_PREVIEW_WALLPAPER_SCRIPT")" > "$UNITY_EVIDENCE/xenial-wallpaper-layout.log" 2>&1
    # Store an explicit configuration gate separate from visual inspection.
    if grep -Fq 'UNITY_XENIAL_WALLPAPER_CONFIGURED' "$UNITY_EVIDENCE/xenial-wallpaper-layout.log" "$UNITY_EVIDENCE/plasmashell.log"; then
        printf '0\n' > "$UNITY_EVIDENCE/xenial-wallpaper-config-exit-status.txt"
    else
        printf '1\n' > "$UNITY_EVIDENCE/xenial-wallpaper-config-exit-status.txt"
        echo "Wallpaper configuration marker missing" >&2
    fi
fi
if [[ "${UNITY_LOGIN_SHELL_GATE:-}" == 1 ]]; then
    # Do not remove or create panels via D-Bus in this gate. The default
    # layout script of the selected shell must do the work.
    [[ "$PLASMA_DEFAULT_SHELL" == org.unityplasma.desktop ]]
    timeout 15 gdbus call --session --dest org.kde.plasmashell --object-path /PlasmaShell \
        --method org.kde.PlasmaShell.evaluateScript "$(cat tests/login-layout-audit.js)" > "$UNITY_EVIDENCE/login-layout-audit.log" 2>&1
    audit_rc=0
    python3 tools/check-login-layout.py "$UNITY_EVIDENCE/login-layout-audit.log" \
        > "$UNITY_EVIDENCE/login-layout-audit.json" 2> "$UNITY_EVIDENCE/login-layout-audit-check.log" || audit_rc=$?
    printf '%s\n' "$audit_rc" > "$UNITY_EVIDENCE/login-layout-audit-exit-status.txt"
    [[ "$audit_rc" == 0 ]]
else
if [[ -n "${UNITY_LAUNCHER_STAGE:-}" ]]; then
    # This is a fresh private configuration/session bus, never the host.
    gdbus call --session --dest org.kde.plasmashell --object-path /PlasmaShell --method org.kde.PlasmaShell.evaluateScript '
var old = panels();
for (var i = 0; i < old.length; ++i) old[i].remove();
' > "$UNITY_EVIDENCE/remove-default-panels.log" 2>&1
fi
if [[ -n "${UNITY_OUTPUT_PROBE:-}" ]]; then
    # Only the private bus and fresh XDG configuration reach this branch.
    [[ -x "$UNITY_OUTPUT_PROBE" && -n "${UNITY_LAUNCHER_STAGE:-}" ]]
    gdbus call --session --dest org.kde.plasmashell --object-path /PlasmaShell --method org.kde.PlasmaShell.evaluateScript '
if (screenCount !== 2) throw new Error("Expected two screens, got "+screenCount);
for (var i=0;i<screenCount;++i) {
    var p=new Panel("org.unityplasma.panel");
    p.screen=i; p.location="top"; p.height=24; p.lengthMode="fill"; p.hiding="none"; p.floating=false;
    var menu=p.addWidget("org.kde.plasma.appmenu");
    if (!menu) throw new Error("Missing appmenu");
    menu.currentConfigGroup=["General"]; menu.writeConfig("compactView",false); menu.reloadConfig();
    // Only the first screen hosts the tray in this initial candidate.
    if(i===0 && !p.addWidget("org.kde.plasma.systemtray")) throw new Error("Missing tray");
    var l=new Panel("org.unityplasma.launcher");
    l.screen=i; l.location="left"; l.height=64; l.lengthMode="fill"; l.hiding="none"; l.floating=false;
    print("UNITY_OUTPUT_LAYOUT "+JSON.stringify({screen:i,panel:p.id,launcher:l.id,panelScreen:p.screen,launcherScreen:l.screen,geometry:screenGeometry(i)}));
}
' > "$UNITY_EVIDENCE/output-layout.log" 2>&1
else
gdbus call --session --dest org.kde.plasmashell --object-path /PlasmaShell --method org.kde.PlasmaShell.evaluateScript '
if (knownPanelTypes.indexOf("org.unityplasma.panel") < 0) throw new Error("Unity panel missing: " + knownPanelTypes);
var p = new Panel("org.unityplasma.panel");
p.location = "top";
p.height = 24;
p.lengthMode = "fill";
p.hiding = "none";
p.floating = false;
if (p.type !== "org.unityplasma.panel") throw new Error("Unexpected panel type: " + p.type);
print("UNITY_PANEL " + p.id + " " + p.type + " " + p.height + " " + p.location);
' > "$UNITY_EVIDENCE/layout.log" 2>&1
if [[ -n "${UNITY_INDICATOR_PROBE:-}" || -n "${UNITY_DASH_PROBE:-}" || -n "${UNITY_PREVIEW:-}" ]]; then
    gdbus call --session --dest org.kde.plasmashell --object-path /PlasmaShell --method org.kde.PlasmaShell.evaluateScript '
var list=panels(); var p=null;
for(var i=0;i<list.length;++i) if(list[i].type==="org.unityplasma.panel") p=list[i];
if(!p) throw new Error("Unity panel missing");
var tray=p.addWidget("org.kde.plasma.systemtray");
if(!tray) throw new Error("Stock system tray unavailable");
print("UNITY_TRAY_ADDED "+tray.id);
' > "$UNITY_EVIDENCE/indicator-layout.log" 2>&1
fi
if [[ -n "${UNITY_MENU_PROBE:-}" || -n "${UNITY_DASH_PROBE:-}" || -n "${UNITY_PREVIEW:-}" ]]; then
    gdbus call --session --dest org.kde.plasmashell --object-path /PlasmaShell --method org.kde.PlasmaShell.evaluateScript '
var panelsList = panels();
var p = null;
for (var i=0; i<panelsList.length; ++i)
    if (panelsList[i].type === "org.unityplasma.panel") p = panelsList[i];
if (!p) throw new Error("Unity panel missing");
var menu = p.addWidget("org.kde.plasma.appmenu");
if (!menu) throw new Error("Stock global menu unavailable");
menu.currentConfigGroup = ["General"];
menu.writeConfig("compactView", false);
menu.reloadConfig();
print("UNITY_MENU_ADDED " + menu.id);
' > "$UNITY_EVIDENCE/menu-layout.log" 2>&1
fi
if [[ -n "${UNITY_LAUNCHER_STAGE:-}" ]]; then
    gdbus call --session --dest org.kde.plasmashell --object-path /PlasmaShell --method org.kde.PlasmaShell.evaluateScript '
if (knownPanelTypes.indexOf("org.unityplasma.launcher") < 0) throw new Error("Unity launcher missing");
var p = new Panel("org.unityplasma.launcher");
p.location = "left";
p.height = 64;
p.lengthMode = "fill";
p.hiding = "none";
p.floating = false;
if (p.type !== "org.unityplasma.launcher") throw new Error("Unexpected launcher type: " + p.type);
print("UNITY_LAUNCHER " + p.id + " " + p.type + " " + p.height + " " + p.location);
' > "$UNITY_EVIDENCE/launcher-layout.log" 2>&1
fi
fi # single-output layout
fi # alternate shell gate; no panel replacement above
for ((i=0;i<20;i++)); do
    if [[ -s "$UNITY_STAGE/contents/ui/native-panel.png" ]]; then
        sleep 1
        cp "$UNITY_STAGE/contents/ui/native-panel.png" "$UNITY_EVIDENCE/native-panel.png"
        break
    fi
    kill -0 "$shell_pid"
    sleep 1
done
[[ -s "$UNITY_EVIDENCE/native-panel.png" ]]
grep -q 'UNITY_NATIVE_CAPTURE true' "$UNITY_EVIDENCE/plasmashell.log"
if [[ -n "${UNITY_LAUNCHER_STAGE:-}" ]]; then
    for ((i=0;i<20;i++)); do
        if [[ -s "$UNITY_LAUNCHER_STAGE/contents/ui/native-launcher.png" ]]; then
            sleep 1
            cp "$UNITY_LAUNCHER_STAGE/contents/ui/native-launcher.png" "$UNITY_EVIDENCE/native-launcher.png"
            break
        fi
        kill -0 "$shell_pid"
        sleep 1
    done
    [[ -s "$UNITY_EVIDENCE/native-launcher.png" ]]
    grep -q 'UNITY_LAUNCHER_CAPTURE true' "$UNITY_EVIDENCE/plasmashell.log"
fi
if [[ -n "${UNITY_PREVIEW:-}" ]]; then
    # Initial disposable app has no watchdog or scripted interaction.
    # The private desktop entry also allows reopening it from the Dash.
    [[ -x "${UNITY_PREVIEW_PROBE:?}" ]]
    "$XDG_DATA_HOME/unity-pin-probe" &
    fixture_pid=$!
    trap 'kill "$fixture_pid" "$shell_pid" 2>/dev/null || true; wait "$fixture_pid" "$shell_pid" 2>/dev/null || true' EXIT
    touch "$UNITY_EVIDENCE/preview-ready"
    # Capture initial composed desktop once; never capture the host output.
    bash "$PWD/tools/preview-evidence.sh" > "$UNITY_EVIDENCE/preview-evidence.log" 2>&1 || true
    # Keep the desktop alive after the fixture closes.
    wait "$shell_pid"
    exit 0
fi
if [[ -n "${UNITY_WINDOW_PROBE:-}" ]]; then
    # This executable is built from our fixture source; the current Wayland
    # connection and D-Bus session were established by the nested compositor.
    [[ -x "$UNITY_WINDOW_PROBE" ]]
    "$UNITY_WINDOW_PROBE" > "$UNITY_EVIDENCE/window-probe.log" 2>&1 &
    fixture_pid=$!
    trap 'kill "$fixture_pid" "$shell_pid" 2>/dev/null || true; wait "$fixture_pid" "$shell_pid" 2>/dev/null || true' EXIT
    for ((i=0;i<30;i++)); do
        if [[ -s "$UNITY_STAGE/contents/ui/window-closed.png" ]]; then break; fi
        kill -0 "$shell_pid"
        sleep 1
    done
    for state in window-a window-b window-maximized window-closed; do
        [[ -s "$UNITY_STAGE/contents/ui/$state.png" ]]
        grep -q "UNITY_WINDOW_STATE $state true" "$UNITY_EVIDENCE/plasmashell.log"
        cp "$UNITY_STAGE/contents/ui/$state.png" "$UNITY_EVIDENCE/$state.png"
    done
    wait "$fixture_pid"
fi
if [[ -n "${UNITY_CONTROL_PROBE:-}" ]]; then
    [[ -x "$UNITY_CONTROL_PROBE" ]]
    "$UNITY_CONTROL_PROBE" --controls > "$UNITY_EVIDENCE/control-probe.log" 2>&1 &
    fixture_pid=$!
    trap 'kill "$fixture_pid" "$shell_pid" 2>/dev/null || true; wait "$fixture_pid" "$shell_pid" 2>/dev/null || true' EXIT
    for ((i=0;i<28;i++)); do
        if [[ -s "$UNITY_STAGE/contents/ui/control-closed.png" ]]; then break; fi
        kill -0 "$shell_pid"
        sleep 1
    done
    result=0
    for state in control-maximized control-restored control-remaximized control-minimized control-reactivated control-closed; do
        if [[ -s "$UNITY_STAGE/contents/ui/$state.png" ]]; then
            cp "$UNITY_STAGE/contents/ui/$state.png" "$UNITY_EVIDENCE/$state.png"
            grep -q "UNITY_CONTROL_STATE $state true" "$UNITY_EVIDENCE/plasmashell.log" || result=1
        else
            result=1
        fi
    done
    if [[ "$result" != 0 ]]; then exit 1; fi
    wait "$fixture_pid"
    grep -q 'fixture close event' "$UNITY_EVIDENCE/control-probe.log"
fi
if [[ -n "${UNITY_TASK_PROBE:-}" ]]; then
    [[ -x "$UNITY_TASK_PROBE" && -n "${UNITY_LAUNCHER_STAGE:-}" ]]
    "$UNITY_TASK_PROBE" --launcher > "$UNITY_EVIDENCE/task-probe.log" 2>&1 &
    fixture_pid=$!
    trap 'kill "$fixture_pid" "$shell_pid" 2>/dev/null || true; wait "$fixture_pid" "$shell_pid" 2>/dev/null || true' EXIT
    for ((i=0;i<25;i++)); do
        if [[ -s "$UNITY_LAUNCHER_STAGE/contents/ui/task-closed.png" ]]; then break; fi
        kill -0 "$shell_pid"
        sleep 1
    done
    failed=0
    for state in task-running task-minimized task-reactivated task-closed; do
        if [[ -s "$UNITY_LAUNCHER_STAGE/contents/ui/$state.png" ]]; then
            cp "$UNITY_LAUNCHER_STAGE/contents/ui/$state.png" "$UNITY_EVIDENCE/$state.png"
            grep -q "UNITY_TASK_STATE $state true" "$UNITY_EVIDENCE/plasmashell.log" || failed=1
        else
            failed=1
        fi
    done
    [[ "$failed" == 0 ]]
    wait "$fixture_pid"
    grep -q 'fixture close event' "$UNITY_EVIDENCE/task-probe.log"
fi
if [[ -n "${UNITY_PIN_PROBE:-}" ]]; then
    failed=0
    for ((i=0;i<30;i++)); do
        if [[ -s "$UNITY_LAUNCHER_STAGE/contents/ui/pin-stopped-again.png" ]]; then break; fi
        kill -0 "$shell_pid"
        sleep 1
    done
    for state in pin-stopped pin-running pin-minimized pin-reactivated pin-stopped-again; do
        if [[ -s "$UNITY_LAUNCHER_STAGE/contents/ui/$state.png" ]]; then
            cp "$UNITY_LAUNCHER_STAGE/contents/ui/$state.png" "$UNITY_EVIDENCE/$state.png"
            grep -q "UNITY_PIN_STATE $state true" "$UNITY_EVIDENCE/plasmashell.log" || failed=1
        else
            failed=1
        fi
    done
    [[ "$failed" == 0 ]]
    grep -q 'fixture close event' "$UNITY_EVIDENCE/pin-probe.log"
fi
if [[ -n "${UNITY_GROUP_PROBE:-}" ]]; then
    [[ -x "$UNITY_GROUP_PROBE" && -n "${UNITY_LAUNCHER_STAGE:-}" ]]
    "$UNITY_GROUP_PROBE" --group > "$UNITY_EVIDENCE/group-probe.log" 2>&1 &
    fixture_pid=$!
    trap 'kill "$fixture_pid" "$shell_pid" 2>/dev/null || true; wait "$fixture_pid" "$shell_pid" 2>/dev/null || true' EXIT
    for ((i=0;i<30;i++)); do
        [[ ! -s "$UNITY_LAUNCHER_STAGE/contents/ui/group-closed.png" ]] || break
        kill -0 "$shell_pid"
        sleep 1
    done
    failed=0
    for state in group-running group-menu group-selected group-closed; do
        if [[ -s "$UNITY_LAUNCHER_STAGE/contents/ui/$state.png" ]]; then
            cp "$UNITY_LAUNCHER_STAGE/contents/ui/$state.png" "$UNITY_EVIDENCE/$state.png"
            grep -q "UNITY_GROUP_STATE $state true" "$UNITY_EVIDENCE/plasmashell.log" || failed=1
        else
            failed=1
        fi
    done
    [[ "$failed" == 0 ]]
    wait "$fixture_pid"
    [[ "$(grep -c 'fixture close event' "$UNITY_EVIDENCE/group-probe.log")" -eq 2 ]]
fi
if [[ -n "${UNITY_MENU_PROBE:-}" ]]; then
    [[ -x "$UNITY_MENU_PROBE" ]]
    # Record registrar presence without contacting the host session bus.
    gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus --method org.freedesktop.DBus.NameHasOwner com.canonical.AppMenu.Registrar > "$UNITY_EVIDENCE/menu-registrar.log" 2>&1 || true
    # Trace only menu-update signals on the already verified private bus.
    dbus-monitor --session "type='signal',interface='com.canonical.dbusmenu'" "type='method_call',interface='com.canonical.dbusmenu',member='GetLayout'" > "$UNITY_EVIDENCE/menu-dbus-signals.log" 2>&1 &
    monitor_pid=$!
    trap 'kill "$monitor_pid" "$shell_pid" 2>/dev/null || true; wait "$monitor_pid" "$shell_pid" 2>/dev/null || true' EXIT
    sleep 1
    QT_QPA_PLATFORMTHEME=kde "$UNITY_MENU_PROBE" > "$UNITY_EVIDENCE/menu-probe.log" 2>&1 &
    fixture_pid=$!
    trap 'kill "$monitor_pid" "$fixture_pid" "$shell_pid" 2>/dev/null || true; wait "$monitor_pid" "$fixture_pid" "$shell_pid" 2>/dev/null || true' EXIT
    python3 tools/menu-export-probe.py "$UNITY_EVIDENCE" > "$UNITY_EVIDENCE/menu-export-probe.log" 2>&1 &
    export_pid=$!
    trap 'kill "$export_pid" "$monitor_pid" "$fixture_pid" "$shell_pid" 2>/dev/null || true; wait "$export_pid" "$monitor_pid" "$fixture_pid" "$shell_pid" 2>/dev/null || true' EXIT
    for ((i=0;i<34;i++)); do
        [[ ! -s "$UNITY_STAGE/contents/ui/menu-closed.png" ]] || break
        kill -0 "$shell_pid"
        sleep 1
    done
    failed=0
    for state in menu-a menu-b menu-c menu-closed; do
        if [[ -s "$UNITY_STAGE/contents/ui/$state.png" ]]; then
            cp "$UNITY_STAGE/contents/ui/$state.png" "$UNITY_EVIDENCE/$state.png"
            grep -q "UNITY_MENU_STATE $state true" "$UNITY_EVIDENCE/plasmashell.log" || failed=1
        else
            failed=1
        fi
    done
    wait "$export_pid" || failed=1
    wait "$fixture_pid" || failed=1
    kill "$monitor_pid" 2>/dev/null || true
    wait "$monitor_pid" 2>/dev/null || true
    grep -q 'menu fixture closed' "$UNITY_EVIDENCE/menu-probe.log" || failed=1
    [[ "$failed" == 0 ]]
fi
if [[ -n "${UNITY_INDICATOR_PROBE:-}" ]]; then
    [[ -x "$UNITY_INDICATOR_PROBE" ]]
    date +%s > "$UNITY_EVIDENCE/indicator-start.txt"
    QT_QPA_PLATFORMTHEME=kde "$UNITY_INDICATOR_PROBE" --indicators > "$UNITY_EVIDENCE/indicator-probe.log" 2>&1 &
    fixture_pid=$!
    trap 'kill "$fixture_pid" "$shell_pid" 2>/dev/null || true; wait "$fixture_pid" "$shell_pid" 2>/dev/null || true' EXIT
    # Poll the private watcher and resolve registrations to the known fixture PID.
    python3 tools/indicator-probe.py "$UNITY_EVIDENCE" "$fixture_pid" > "$UNITY_EVIDENCE/indicator-check.log" 2>&1 || indicator_failed=1
    wait "$fixture_pid" || indicator_failed=1
    date +%s > "$UNITY_EVIDENCE/indicator-end.txt"
    for p in "$UNITY_STAGE"/contents/ui/indicator-*.png; do
        [[ -f "$p" ]] && cp "$p" "$UNITY_EVIDENCE/"
    done
    grep -q 'UNITY_TRAY_ATTACHED' "$UNITY_EVIDENCE/plasmashell.log" || indicator_failed=1
    python3 tools/check-clock.py "$UNITY_EVIDENCE" > "$UNITY_EVIDENCE/clock-check.log" 2>&1 || indicator_failed=1
    [[ "${indicator_failed:-0}" == 0 ]]
fi
if [[ -n "${UNITY_DASH_PROBE:-}" ]]; then
    [[ -x "$UNITY_DASH_PROBE" && -n "${UNITY_LAUNCHER_STAGE:-}" ]]
    failed=0
    for ((i=0;i<32;i++)); do
        [[ ! -s "$UNITY_LAUNCHER_STAGE/contents/ui/dash-closed.png" ]] || break
        kill -0 "$shell_pid"
        sleep 1
    done
    for state in dash-browse dash-empty dash-search dash-launched dash-closed; do
        if [[ -s "$UNITY_LAUNCHER_STAGE/contents/ui/$state.png" ]]; then
            cp "$UNITY_LAUNCHER_STAGE/contents/ui/$state.png" "$UNITY_EVIDENCE/$state.png"
            grep -q "UNITY_DASH_STATE $state true" "$UNITY_EVIDENCE/plasmashell.log" || failed=1
        else
            failed=1
        fi
    done
    [[ -f "$UNITY_EVIDENCE/dash-probe.log" ]] && grep -q 'dash fixture launched' "$UNITY_EVIDENCE/dash-probe.log" && grep -q 'fixture close event' "$UNITY_EVIDENCE/dash-probe.log" || failed=1
    [[ "$failed" == 0 ]]
fi
if [[ -n "${UNITY_SESSION_PROBE:-}" ]]; then
    failed=0
    for ((i=0;i<20;i++)); do
        [[ ! -s "$UNITY_STAGE/contents/ui/session-closed.png" ]] || break
        kill -0 "$shell_pid"
        sleep 1
    done
    for state in session-open session-closed; do
        if [[ -s "$UNITY_STAGE/contents/ui/$state.png" ]]; then
            cp "$UNITY_STAGE/contents/ui/$state.png" "$UNITY_EVIDENCE/$state.png"
            grep -q "UNITY_SESSION_STATE $state true" "$UNITY_EVIDENCE/plasmashell.log" || failed=1
        else
            failed=1
        fi
    done
    grep -q 'UNITY_SESSION_INTERCEPTED ' "$UNITY_EVIDENCE/plasmashell.log" || failed=1
    grep -q 'UNITY_SESSION_REJECTED true' "$UNITY_EVIDENCE/plasmashell.log" || failed=1
    grep -q 'UNITY_SESSION_ROUTE_PASS true' "$UNITY_EVIDENCE/plasmashell.log" || failed=1
    [[ "$failed" == 0 ]]
fi
if [[ -n "${UNITY_OUTPUT_PROBE:-}" ]]; then
    # Read-only diagnostic, loaded solely into the private nested KWin bus.
    script="$(realpath tests/output-geometry.js)"
    gdbus call --session --dest org.kde.KWin --object-path /Scripting --method org.kde.kwin.Scripting.loadScript "$script" "unityplasma-output-geometry" > "$UNITY_EVIDENCE/kwin-script-load.log" 2>&1
    script_id="$(python3 - "$UNITY_EVIDENCE/kwin-script-load.log" <<'PYSCRIPT'
import pathlib,re,sys
s=pathlib.Path(sys.argv[1]).read_text()
m=re.fullmatch(r"\s*\((?:int32\s+)?(\d+),\)\s*",s)
if not m: raise SystemExit("Invalid nested script ID: "+s)
print(m.group(1))
PYSCRIPT
)"
    gdbus call --session --dest org.kde.KWin --object-path "/Scripting/Script$script_id" --method org.kde.kwin.Script.run > "$UNITY_EVIDENCE/kwin-script-run.log" 2>&1
    for ((i=0;i<8;i++)); do
        if grep -q 'UNITY_KWIN_GEOMETRY ' "$UNITY_EVIDENCE/kwin.log"; then break; fi
        sleep 1
    done
    "$UNITY_OUTPUT_PROBE" > "$UNITY_EVIDENCE/output-probe.log" 2>&1 &
    fixture_pid=$!
    trap 'kill "$fixture_pid" "$shell_pid" 2>/dev/null || true; wait "$fixture_pid" "$shell_pid" 2>/dev/null || true' EXIT
    wait "$fixture_pid"
    sleep 2
    for p in "$UNITY_STAGE"/contents/ui/output-panel-*.png "$UNITY_LAUNCHER_STAGE"/contents/ui/output-launcher-*.png; do
        [[ ! -f "$p" ]] || cp "$p" "$UNITY_EVIDENCE/"
    done
    gdbus call --session --dest org.kde.KWin --object-path /Scripting --method org.kde.kwin.Scripting.unloadScript "unityplasma-output-geometry" > "$UNITY_EVIDENCE/kwin-script-unload.log" 2>&1 || true
    python3 tools/check-outputs.py "$UNITY_EVIDENCE" > "$UNITY_EVIDENCE/output-check.log" 2>&1
fi
if [[ "${UNITY_LOGIN_SHELL_GATE:-}" == 1 ]]; then
    # Capture only disposable configuration. Require the independent shell
    # file, no stock desktop layout, and successful output qualification.
    config="$XDG_CONFIG_HOME/plasma-org.unityplasma.desktop-appletsrc"
    for ((i=0;i<12;i++)); do
        [[ ! -s "$config" ]] || break
        sleep 1
    done
    [[ -s "$config" && ! -e "$XDG_CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc" ]]
    cp "$config" "$UNITY_EVIDENCE/login-shell-appletsrc"
    python3 - "$config" <<'PY'
import pathlib,sys,re
s=pathlib.Path(sys.argv[1]).read_text()
for plugin in ("org.unityplasma.panel","org.unityplasma.launcher"):
    assert len(re.findall(r"^plugin="+re.escape(plugin)+r"$",s,re.M))==2, plugin
PY
    printf '0\n' > "$UNITY_EVIDENCE/login-shell-config-exit-status.txt"
fi
if [[ "${UNITY_RELOAD_GATE:-}" == 1 ]]; then
    source tools/nested-reload.sh
fi
if [[ "${UNITY_NAMESPACE_GATE:-}" == 1 ]]; then
    kill -TERM "$shell_pid"
    shutdown_rc=0
    wait "$shell_pid" || shutdown_rc=$?
    printf '%s\n' "$shutdown_rc" > "$UNITY_EVIDENCE/namespace/shutdown-exit-status.txt"
    # Preserve graphics initialization details regardless of shutdown result.
    grep -Ei 'qt\.scenegraph\.general|qt\.rhi|GL_VENDOR|GL_RENDERER|GL_VERSION|render loop' \
        "$UNITY_EVIDENCE/plasmashell.log" "$UNITY_EVIDENCE/reload/restarted-plasmashell.log" \
        > "$UNITY_EVIDENCE/namespace/rendering.log" || true
    # Capture/check the final configuration independently of process exit.
    # A crash must remain a gate failure even when all settings survived.
    config_rc=0
    python3 tools/check-config-namespace.py > "$UNITY_EVIDENCE/namespace/check.log" 2>&1 || config_rc=$?
    printf '%s\n' "$config_rc" > "$UNITY_EVIDENCE/namespace/config-check-exit-status.txt"
    if [[ "$shutdown_rc" != 0 ]]; then
        printf '%s\n' "$shutdown_rc" > "$UNITY_EVIDENCE/namespace/exit-status.txt"
        exit "$shutdown_rc"
    fi
    printf '%s\n' "$config_rc" > "$UNITY_EVIDENCE/namespace/exit-status.txt"
    [[ "$config_rc" == 0 ]]
fi
# Save only the private test configuration, not the operator's host config.
if [[ -f "$XDG_CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc" ]]; then
    awk '
        /^\[/ { keep = ($0 ~ /^\[Containments\]\[[0-9]+\]$/); section=$0; next }
        keep && /^plugin=org.unityplasma.panel$/ { print section; print; }
    ' "$XDG_CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc" > "$UNITY_EVIDENCE/nested-panel-config.txt"
fi
if grep -E 'org\.unityplasma\.(panel|launcher)/.*(TypeError|ReferenceError|Binding loop|module .* is not installed|Type .* unavailable)' "$UNITY_EVIDENCE/plasmashell.log"; then
    exit 1
fi
touch "$UNITY_EVIDENCE/nested-pass"
