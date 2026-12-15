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
# Save only the private test configuration, not the operator's host config.
if [[ -f "$XDG_CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc" ]]; then
    awk '
        /^\[/ { keep = ($0 ~ /^\[Containments\]\[[0-9]+\]$/); section=$0; next }
        keep && /^plugin=org.unityplasma.panel$/ { print section; print; }
    ' "$XDG_CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc" > "$UNITY_EVIDENCE/nested-panel-config.txt"
fi
touch "$UNITY_EVIDENCE/nested-pass"
