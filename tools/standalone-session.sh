#!/usr/bin/env bash
set -euo pipefail
[[ -n "${DBUS_SESSION_BUS_ADDRESS:-}" && "$DBUS_SESSION_BUS_ADDRESS" != "$UNITY_HOST_BUS" ]]
root="$(cd "$(dirname "$0")/.." && pwd)"
kwin_wayland --width 1366 --height 768 --scale 1.5 --output-count 2 \
    "$root/tools/standalone-child.sh" > "$UNITYQT_EVIDENCE/kwin.log" 2>&1 &
pid=$!
trap 'kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
for ((i=0;i<75;i++)); do
    if [[ -f "$UNITYQT_EVIDENCE/child-status.txt" ]]; then
        [[ "$(cat "$UNITYQT_EVIDENCE/child-status.txt")" == 0 ]]
        exit 0
    fi
    kill -0 "$pid" || break
    sleep 1
done
echo "Standalone child did not complete" >&2
exit 1
