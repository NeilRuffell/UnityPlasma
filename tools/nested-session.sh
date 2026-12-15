#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
[[ -n "${DBUS_SESSION_BUS_ADDRESS:-}" && "$DBUS_SESSION_BUS_ADDRESS" != "$UNITY_HOST_BUS" ]]
kwin_wayland --width 1366 --height 768 --xwayland "$root/tools/nested-child.sh" > "$UNITY_EVIDENCE/kwin.log" 2>&1 &
kwin_pid=$!
trap 'kill "$kwin_pid" 2>/dev/null || true; wait "$kwin_pid" 2>/dev/null || true' EXIT
for ((i=0;i<65;i++)); do
    [[ ! -f "$UNITY_EVIDENCE/nested-pass" ]] || exit 0
    kill -0 "$kwin_pid" || break
    sleep 1
done
[[ -f "$UNITY_EVIDENCE/nested-pass" ]]
