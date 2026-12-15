#!/usr/bin/env bash
set -euo pipefail
: "${UNITY_EVIDENCE:?}" "${UNITY_HOST_BUS+x}"
[[ -n "${DBUS_SESSION_BUS_ADDRESS:-}" && "$DBUS_SESSION_BUS_ADDRESS" != "$UNITY_HOST_BUS" ]]
root="$(cd "$(dirname "$0")/.." && pwd)"
# Separate supervisor observes the child's exit even when KWin keeps running.
rc=0
bash "$root/tools/nested-child.sh" || rc=$?
printf '%s\n' "$rc" > "$UNITY_EVIDENCE/child-exit-status.tmp"
mv "$UNITY_EVIDENCE/child-exit-status.tmp" "$UNITY_EVIDENCE/child-exit-status.txt"
exit "$rc"
