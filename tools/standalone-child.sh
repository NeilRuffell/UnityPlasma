#!/usr/bin/env bash
set -euo pipefail
: "${UNITYQT_EVIDENCE:?}" "${UNITYQT_STAGE:?}" "${UNITYQT_HOST_SOCKET:?}" "${UNITY_HOST_BUS+x}"
[[ -n "${DBUS_SESSION_BUS_ADDRESS:-}" && "$DBUS_SESSION_BUS_ADDRESS" != "$UNITY_HOST_BUS" ]]
[[ -n "${WAYLAND_DISPLAY:-}" ]]
socket="$WAYLAND_DISPLAY"
[[ "$socket" == /* ]] || socket="$XDG_RUNTIME_DIR/$socket"
[[ -S "$socket" && "$(realpath "$socket")" != "$UNITYQT_HOST_SOCKET" ]]
export QT_QPA_PLATFORM=wayland
dir="$UNITYQT_EVIDENCE"
root="$(cd "$(dirname "$0")/.." && pwd)"
pid=
finish() {
    rc=$?
    trap - EXIT
    if [[ -n "$pid" ]]; then
        kill "$pid" 2>/dev/null || true
        wait "$pid" 2>/dev/null || true
    fi
    printf '%s\n' "$rc" > "$dir/child-status.tmp"
    mv "$dir/child-status.tmp" "$dir/child-status.txt"
    exit "$rc"
}
trap finish EXIT
"$root/build/standalone/unityqt-shell-probe" \
    "$UNITYQT_STAGE/panel/contents/ui" "$UNITYQT_STAGE/launcher/contents/ui" "$dir" > "$dir/shell.log" 2>&1 &
pid=$!
printf '%s\n' "$pid" > "$dir/shell-pid.txt"
for ((i=0;i<20;i++)); do
    [[ ! -f "$dir/ready" ]] || break
    kill -0 "$pid"
    sleep 1
done
[[ -f "$dir/ready" ]]
timeout 8 gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus \
    --method org.freedesktop.DBus.NameHasOwner org.kde.plasmashell > "$dir/plasma-owner.txt"
[[ "$(cat "$dir/plasma-owner.txt")" == '(false,)' ]]
timeout 8 gdbus call --session --dest org.kde.KWin --object-path /Scripting \
    --method org.kde.kwin.Scripting.loadScript "$root/tests/standalone-geometry.js" unityqt-geometry > "$dir/script-load.log"
script_id="$(python3 - "$dir/script-load.log" <<'PY'
import pathlib,re,sys
m=re.fullmatch(r"\s*\((?:int32\s+)?(\d+),\)\s*",pathlib.Path(sys.argv[1]).read_text())
if not m: raise SystemExit("Invalid script ID")
print(m.group(1))
PY
)"
timeout 8 gdbus call --session --dest org.kde.KWin --object-path "/Scripting/Script$script_id" \
    --method org.kde.kwin.Script.run > "$dir/script-run.log"
for ((i=0;i<5;i++)); do
    grep -q 'UNITYQT_GEOMETRY ' "$dir/kwin.log" && break
    sleep 1
done
python3 "$root/tools/check-standalone.py" "$dir" > "$dir/check.log" 2>&1
touch "$dir/stop"
wait "$pid"
pid=
printf '0\n' > "$dir/shutdown-status.txt"
