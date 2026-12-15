#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
[[ -n "${DBUS_SESSION_BUS_ADDRESS:-}" && "$DBUS_SESSION_BUS_ADDRESS" != "$UNITY_HOST_BUS" ]]
args=(--width 1366 --height 768 --xwayland)
if [[ -n "${UNITY_OUTPUT_PROBE:-}" ]]; then args+=(--output-count 2); fi
kwin_wayland "${args[@]}" "$root/tools/nested-child.sh" > "$UNITY_EVIDENCE/kwin.log" 2>&1 &
kwin_pid=$!
trap 'kill "$kwin_pid" 2>/dev/null || true; wait "$kwin_pid" 2>/dev/null || true' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
if [[ -n "${UNITY_PREVIEW:-}" ]]; then
    for ((i=0;i<65;i++)); do
        if [[ -f "$UNITY_EVIDENCE/preview-ready" ]]; then
            wait "$kwin_pid"
            exit $?
        fi
        kill -0 "$kwin_pid" || break
        sleep 1
    done
    echo "Preview did not reach readiness" >&2
    exit 1
fi
limit=65
if [[ "${UNITY_RELOAD_GATE:-}" == 1 ]]; then limit=140; fi
for ((i=0;i<limit;i++)); do
    [[ ! -f "$UNITY_EVIDENCE/nested-pass" ]] || exit 0
    kill -0 "$kwin_pid" || break
    sleep 1
done
[[ -f "$UNITY_EVIDENCE/nested-pass" ]]
