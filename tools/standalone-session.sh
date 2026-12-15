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
    if [[ "${UNITYQT_RELEASE_GATE:-}" == 1 ]]; then
        python3 - "$root/build/standalone/unityqt-shell" <<'PY'
import os,pathlib,re,sys
exe=pathlib.Path(sys.argv[1]).resolve(strict=True)
assert re.fullmatch(r"[/A-Za-z0-9_.-]+",str(exe))
p=pathlib.Path(os.environ["XDG_DATA_HOME"])/"applications/org.unityqt.shell.desktop"
p.write_text("[Desktop Entry]\nType=Application\nName=UnityQt shell\n"
             f"Exec={exe}\nNoDisplay=true\n"
             "X-KDE-Wayland-Interfaces=org_kde_plasma_window_management\n")
PY
        cp "$XDG_DATA_HOME/applications/org.unityqt.shell.desktop" "$UNITYQT_EVIDENCE/release-protocol.desktop"
    fi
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
if [[ "${UNITYQT_RELEASE_GATE:-}" == 1 ]]; then limit=330; fi
# Native-controls qualification uses fixed virtual outputs: no outer desktop
# window resize can alter the fixture. Other wrappers preserve windowed mode.
if [[ "${UNITYQT_NATIVE_MENU_GATE:-}" != 1 ]]; then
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
fi

dir="$UNITYQT_EVIDENCE"
socket_name="unityqt-${UNITYQT_STAGE##*/}"
socket="$XDG_RUNTIME_DIR/$socket_name"
[[ "$socket_name" =~ ^[A-Za-z0-9-]+$ && ! -e "$socket" && ! -e "$socket.lock" ]]
export UNITYQT_TEST_SOCKET="$socket"
child_pid=
pid=
finish() {
    rc=$?
    trap - EXIT
    if [[ -n "$child_pid" ]]; then
        kill "$child_pid" 2>/dev/null || true
        wait "$child_pid" 2>/dev/null || true
    fi
    if [[ -n "$pid" ]]; then
        kill "$pid" 2>/dev/null || true
        wait "$pid" || true
    fi
    printf '%s\n' "$rc" > "$dir/supervisor-status.txt"
    exit "$rc"
}
trap finish EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
# No positional child and no inherited host Wayland connection. Explicitly
# start the test after the private compositor owns both socket and D-Bus name.
printf 'backend=virtual\nwidth=1366\nheight=768\nscale=1.5\noutputs=2\nsocket=%s\n' "$socket_name" > "$dir/compositor-mode.txt"
python3 "$root/tools/seed-virtual-output-config.py" > "$dir/virtual-output-seed.log" 2>&1
env -u WAYLAND_DISPLAY -u WAYLAND_SOCKET -u DISPLAY kwin_wayland \
    --virtual --socket "$socket_name" --width 1366 --height 768 --scale 1.5 --output-count 2 \
    > "$dir/kwin.log" 2>&1 &
pid=$!
printf '%s\n' "$pid" > "$dir/compositor-pid.txt"
ready=0
for ((i=0;i<25;i++)); do
    if ! kill -0 "$pid" 2>/dev/null; then
        kwin_rc=0; wait "$pid" || kwin_rc=$?; pid=
        printf '%s\n' "$kwin_rc" > "$dir/compositor-startup-status.txt"
        echo "KWin exited before private socket/service readiness ($kwin_rc)" >&2
        exit 1
    fi
    if [[ -S "$socket" && "$(realpath "$socket")" == "$socket" && "$socket" != "$UNITYQT_HOST_SOCKET" ]]; then
        if timeout 2 gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus \
            --method org.freedesktop.DBus.GetConnectionUnixProcessID org.kde.KWin > "$dir/compositor-bus-pid.txt" 2>> "$dir/compositor-readiness.log" &&
            python3 - "$dir/compositor-bus-pid.txt" "$pid" <<'PY'
import pathlib,re,sys
m=re.fullmatch(r"\s*\((?:uint32\s+)?(\d+),\)\s*",pathlib.Path(sys.argv[1]).read_text())
assert m and int(m.group(1))==int(sys.argv[2]),"Private KWin D-Bus owner PID mismatch"
PY
        then
            if timeout 2 gdbus introspect --session --dest org.kde.KWin --object-path /Scripting \
                > "$dir/compositor-scripting.log" 2>> "$dir/compositor-readiness.log" &&
                grep -q 'org.kde.kwin.Scripting' "$dir/compositor-scripting.log"; then
                ready=1;break
            fi
        fi
    fi
    sleep 1
done
if [[ "$ready" != 1 ]]; then
    printf '1\n' > "$dir/compositor-startup-status.txt"
    echo "Private KWin socket or scripting service not ready" >&2
    exit 1
fi
printf '0\n' > "$dir/compositor-startup-status.txt"
export WAYLAND_DISPLAY="$socket_name"
unset WAYLAND_SOCKET
printf 'Starting supervised child on %s\n' "$WAYLAND_DISPLAY" > "$dir/child-launch.log"
bash "$child" >> "$dir/child-launch.log" 2>&1 &
child_pid=$!
printf '%s\n' "$child_pid" > "$dir/child-pid.txt"
for ((i=0;i<limit;i++)); do
    if ! kill -0 "$child_pid" 2>/dev/null; then
        child_rc=0; wait "$child_pid" || child_rc=$?; child_pid=
        printf '%s\n' "$child_rc" > "$dir/child-process-status.txt"
        [[ "$child_rc" == 0 && -f "$dir/child-status.txt" && "$(cat "$dir/child-status.txt")" == 0 ]]
        exit 0
    fi
    if ! kill -0 "$pid" 2>/dev/null; then
        kwin_rc=0; wait "$pid" || kwin_rc=$?; pid=
        printf '%s\n' "$kwin_rc" > "$dir/compositor-early-exit-status.txt"
        echo "KWin exited while qualification child was running" >&2
        exit 1
    fi
    sleep 1
done
echo "Supervised qualification child exceeded its deadline" >&2
exit 1
