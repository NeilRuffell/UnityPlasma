#!/usr/bin/env bash
set -euo pipefail
[[ -n "${DBUS_SESSION_BUS_ADDRESS:-}" && "$DBUS_SESSION_BUS_ADDRESS" != "$UNITY_HOST_BUS" ]]
root="$(cd "$(dirname "$0")/.." && pwd)"
if [[ "${UNITYQT_TASK_GATE:-}" == 1 ]]; then
    # KWin checks the canonical executable in a matching KService desktop entry.
    # This file and cache are private to the nested session; no global bypass.
    python3 - "$root/build/standalone/unityqt-shell-probe" <<'PY'
import os,pathlib,re,sys
exe=pathlib.Path(sys.argv[1]).resolve(strict=True)
if not re.fullmatch(r"[/A-Za-z0-9_.-]+",str(exe)):
    raise SystemExit("Unsupported executable path for qualification desktop entry")
d=pathlib.Path(os.environ["XDG_DATA_HOME"])/"applications"
d.mkdir(parents=True,exist_ok=True)
p=d/"org.unityqt.shellprobe.desktop"
p.write_text("[Desktop Entry]\nType=Application\nName=UnityQt qualification shell\n"
             f"Exec={exe}\nNoDisplay=true\n"
             # KService reads this extension as a KConfig comma-separated list,
             # not a standard desktop-entry semicolon-separated list.
             "X-KDE-Wayland-Interfaces=org_kde_plasma_window_management"
             + (",org_kde_kwin_fake_input" if os.environ.get("UNITYQT_NATIVE_MENU_GATE")=="1" else "") + "\n")
PY
    cp "$XDG_DATA_HOME/applications/org.unityqt.shellprobe.desktop" "$UNITYQT_EVIDENCE/window-protocol.desktop"
    kbuildsycoca6 --noincremental > "$UNITYQT_EVIDENCE/window-protocol-sycoca.log" 2>&1
    export QT_LOGGING_RULES='kwin_core.debug=true;KWIN_UTILS.debug=true'
fi
child="$root/tools/standalone-child.sh"
limit=75
if [[ "${UNITYQT_RELOAD_GATE:-}" == 1 ]]; then
    child="$root/tools/standalone-reload-child.sh"
    limit=130
fi
if [[ "${UNITYQT_MENU_GATE:-}" == 1 ]]; then limit=180; fi
if [[ "${UNITYQT_TRAY_GATE:-}" == 1 ]]; then limit=230; fi
if [[ "${UNITYQT_NATIVE_MENU_GATE:-}" == 1 ]]; then limit=280; fi
kwin_wayland --width 1366 --height 768 --scale 1.5 --output-count 2 \
    "$child" > "$UNITYQT_EVIDENCE/kwin.log" 2>&1 &
pid=$!
trap 'kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
for ((i=0;i<limit;i++)); do
    if [[ -f "$UNITYQT_EVIDENCE/child-status.txt" ]]; then
        [[ "$(cat "$UNITYQT_EVIDENCE/child-status.txt")" == 0 ]]
        exit 0
    fi
    kill -0 "$pid" || break
    sleep 1
done
echo "Standalone child did not complete" >&2
exit 1
