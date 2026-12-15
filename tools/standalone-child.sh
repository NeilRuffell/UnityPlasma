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
    kill -0 "$pid" || break
    sleep 1
done
# Do not skip independent compositor evidence when client readiness fails.
if [[ -f "$dir/ready" ]]; then
    printf '0\n' > "$dir/readiness-status.txt"
else
    printf '1\n' > "$dir/readiness-status.txt"
fi
if [[ -r "/proc/$pid/maps" ]]; then
    awk '$6 ~ /^\// && $6 ~ /(libQt6|[Pp]lasma|[Ll]ayer[Ss]hell|[Kk]irigami)/ {print $6}' "/proc/$pid/maps" | sort -u > "$dir/runtime-library-paths.txt"
fi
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
check_rc=0
python3 "$root/tools/check-standalone.py" "$dir" > "$dir/check.log" 2>&1 || check_rc=$?
printf '%s\n' "$check_rc" > "$dir/check-status.txt"
# Shut down gracefully even if readiness or geometry fails; preserve both results.
touch "$dir/stop"
shutdown_rc=0
wait "$pid" || shutdown_rc=$?
pid=
printf '%s\n' "$shutdown_rc" > "$dir/shutdown-status.txt"
[[ "$(cat "$dir/readiness-status.txt")" == 0 && "$check_rc" == 0 && "$shutdown_rc" == 0 ]]
