#!/usr/bin/env bash
set -euo pipefail
: "${UNITYQT_EVIDENCE:?}" "${UNITYQT_TEST_SOCKET:?}" "${UNITYQT_HOST_SOCKET:?}" "${UNITY_HOST_BUS+x}" "${UNITYQT_STAGE:?}" "${WAYLAND_DISPLAY:?}" "${DBUS_SESSION_BUS_ADDRESS:?}"
[[ "${UNITYQT_NATIVE_MENU_GATE:-}" == 1 && "$DBUS_SESSION_BUS_ADDRESS" != "$UNITY_HOST_BUS" ]]
socket="$WAYLAND_DISPLAY"
[[ "$socket" == /* ]] || socket="$XDG_RUNTIME_DIR/$socket"
[[ -S "$socket" && "$(realpath "$socket")" == "$UNITYQT_TEST_SOCKET" &&
   "$UNITYQT_TEST_SOCKET" != "$UNITYQT_HOST_SOCKET" && -z "${WAYLAND_SOCKET+x}" ]]
[[ "$XDG_CONFIG_HOME" == "$UNITYQT_STAGE/config" && "$XDG_DATA_HOME" == "$UNITYQT_STAGE/data" ]]
[[ -f "$UNITYQT_EVIDENCE/compositor-mode.txt" ]]
grep -qx 'backend=virtual' "$UNITYQT_EVIDENCE/compositor-mode.txt"
command -v kscreen-doctor >/dev/null || { echo "Missing kscreen-doctor (KDE display-management utility); no settings changed"; exit 1; }
# Force native, in-process Wayland backend; no DBus backend service or X11 fallback.
doctor() {
    timeout 15 env -u DISPLAY -u WAYLAND_SOCKET QT_QPA_PLATFORM=wayland \
        WAYLAND_DISPLAY="$UNITYQT_TEST_SOCKET" KSCREEN_BACKEND=KWayland KSCREEN_BACKEND_INPROCESS=1 \
        kscreen-doctor "$@"
}
doctor -j > "$UNITYQT_EVIDENCE/virtual-outputs-before.json"
verify() {
    python3 - "$1" "$2" <<'PY'
import json,sys
config=json.load(open(sys.argv[1]))
outputs=config["outputs"]
assert len(outputs)==2 and {o["name"] for o in outputs}=={"Virtual-0","Virtual-1"},outputs
for o in outputs:
    assert o["connected"] and o["enabled"],o
    modes=[m for m in o["modes"] if m["id"]==o["currentModeId"]]
    assert len(modes)==1 and modes[0]["size"]=={"width":2049,"height":1152},o
    if sys.argv[2]=="after":
        assert abs(o["scale"]-1.5)<.001,o
        assert o["pos"]=={"x":0 if o["name"]=="Virtual-0" else 1366,"y":0},o
    print(o["name"],"scale",o["scale"],"position",o["pos"],"mode",modes[0]["size"])
PY
}
# Fail closed unless this really is the expected private virtual topology.
verify "$UNITYQT_EVIDENCE/virtual-outputs-before.json" before
doctor output.Virtual-0.scale.1.5 output.Virtual-0.position.0,0 \
       output.Virtual-1.scale.1.5 output.Virtual-1.position.1366,0
doctor -j > "$UNITYQT_EVIDENCE/virtual-outputs-after.json"
verify "$UNITYQT_EVIDENCE/virtual-outputs-after.json" after
echo "PASS: configured and reread both private virtual outputs at 150%; compositor geometry checks still required"
