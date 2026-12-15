#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
[[ -n "${DBUS_SESSION_BUS_ADDRESS:-}" && "$DBUS_SESSION_BUS_ADDRESS" != "$UNITY_HOST_BUS" ]]
args=(--width 1366 --height 768 --xwayland)
if [[ -n "${UNITY_OUTPUT_PROBE:-}" ]]; then args+=(--output-count 2); fi
kwin_wayland "${args[@]}" "$root/tools/nested-child-supervisor.sh" > "$UNITY_EVIDENCE/kwin.log" 2>&1 &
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
        [[ ! -f "$UNITY_EVIDENCE/child-exit-status.txt" ]] || break
        kill -0 "$kwin_pid" || break
        sleep 1
    done
    echo "Preview did not reach readiness" >&2
    exit 1
fi
limit=65
if [[ "${UNITY_RELOAD_GATE:-}" == 1 ]]; then limit=140; fi
for ((i=0;i<limit;i++)); do
    if [[ -f "$UNITY_EVIDENCE/child-exit-status.txt" ]]; then
        rc="$(cat "$UNITY_EVIDENCE/child-exit-status.txt")"
        if [[ "$rc" != 0 ]]; then
            printf 'Nested child failed (%s); closing nested KWin.\n' "$rc" >&2
            exit 1
        fi
        [[ -f "$UNITY_EVIDENCE/nested-pass" ]] && exit 0
        echo "Nested child exited without pass marker" >&2
        exit 1
    fi
    kill -0 "$kwin_pid" || break
    sleep 1
done
[[ -f "$UNITY_EVIDENCE/nested-pass" && -f "$UNITY_EVIDENCE/child-exit-status.txt" && "$(cat "$UNITY_EVIDENCE/child-exit-status.txt")" == 0 ]]
