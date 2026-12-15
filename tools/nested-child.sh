#!/usr/bin/env bash
set -euo pipefail
: "${UNITY_EVIDENCE:?}" "${UNITY_STAGE:?}" "${UNITY_HOST_BUS+x}"
[[ -n "${DBUS_SESSION_BUS_ADDRESS:-}" && "$DBUS_SESSION_BUS_ADDRESS" != "$UNITY_HOST_BUS" ]]
export QT_QPA_PLATFORM=wayland
plasmashell > "$UNITY_EVIDENCE/plasmashell.log" 2>&1 &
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
if [[ -n "${UNITY_LAUNCHER_STAGE:-}" ]]; then
    # This is a fresh private configuration/session bus, never the host.
    gdbus call --session --dest org.kde.plasmashell --object-path /PlasmaShell --method org.kde.PlasmaShell.evaluateScript '
var old = panels();
for (var i = 0; i < old.length; ++i) old[i].remove();
' > "$UNITY_EVIDENCE/remove-default-panels.log" 2>&1
fi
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
# Save only the private test configuration, not the operator's host config.
if [[ -f "$XDG_CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc" ]]; then
    awk '
        /^\[/ { keep = ($0 ~ /^\[Containments\]\[[0-9]+\]$/); section=$0; next }
        keep && /^plugin=org.unityplasma.panel$/ { print section; print; }
    ' "$XDG_CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc" > "$UNITY_EVIDENCE/nested-panel-config.txt"
fi
if grep -E 'org\.unityplasma\.(panel|launcher)/.*(TypeError|ReferenceError|Binding loop)' "$UNITY_EVIDENCE/plasmashell.log"; then
    exit 1
fi
touch "$UNITY_EVIDENCE/nested-pass"
