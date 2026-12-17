#!/usr/bin/env bash
set -euo pipefail
: "${UNITYQT_EVIDENCE:?}" "${UNITYQT_STAGE:?}" "${UNITYQT_HOST_SOCKET:?}" "${UNITY_HOST_BUS+x}"
[[ -n "${DBUS_SESSION_BUS_ADDRESS:-}" && "$DBUS_SESSION_BUS_ADDRESS" != "$UNITY_HOST_BUS" ]]
[[ -n "${WAYLAND_DISPLAY:-}" ]]
socket="$WAYLAND_DISPLAY"
[[ "$socket" == /* ]] || socket="$XDG_RUNTIME_DIR/$socket"
[[ -S "$socket" && "$(realpath "$socket")" != "$UNITYQT_HOST_SOCKET" ]]
if [[ "${UNITYQT_NATIVE_MENU_GATE:-}" == 1 ]]; then
    [[ -n "${UNITYQT_TEST_SOCKET:-}" && "$(realpath "$socket")" == "$UNITYQT_TEST_SOCKET" ]]
fi
unset WAYLAND_SOCKET
export QT_QPA_PLATFORM=wayland
dir="$UNITYQT_EVIDENCE"
root="$(cd "$(dirname "$0")/.." && pwd)"
pid= fixture= menu_pid=
finish() {
    rc=$?
    trap - EXIT
    for p in "$pid" "$fixture" "$menu_pid"; do
        [[ -z "$p" ]] || { kill "$p" 2>/dev/null || true; wait "$p" 2>/dev/null || true; }
    done
    printf '%s\n' "$rc" > "$dir/child-status.tmp"
    mv "$dir/child-status.tmp" "$dir/child-status.txt"
    exit "$rc"
}
trap finish EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
owner() {
    timeout 8 gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus \
        --method org.freedesktop.DBus.GetNameOwner org.kde.KWin
}
snapshot() {
    local dest="$1" phase="$2" offset script_id
    mkdir -p "$dest"
    owner > "$dest/kwin-owner.txt"
    timeout 8 gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus \
        --method org.freedesktop.DBus.NameHasOwner org.kde.plasmashell > "$dest/plasma-owner.txt"
    [[ "$(cat "$dest/plasma-owner.txt")" == '(false,)' ]]
    offset="$(wc -l < "$dir/kwin.log")"
    timeout 8 gdbus call --session --dest org.kde.KWin --object-path /Scripting \
        --method org.kde.kwin.Scripting.loadScript "$root/tests/standalone-geometry.js" "unityqt-reload-$phase" > "$dest/script-load.log"
    script_id="$(python3 - "$dest/script-load.log" <<'PY'
import pathlib,re,sys
m=re.fullmatch(r"\s*\((?:int32\s+)?(\d+),\)\s*",pathlib.Path(sys.argv[1]).read_text())
if not m: raise SystemExit("Invalid script ID")
print(m.group(1))
PY
)"
    timeout 8 gdbus call --session --dest org.kde.KWin --object-path "/Scripting/Script$script_id" \
        --method org.kde.kwin.Script.run > "$dest/script-run.log"
    for ((i=0;i<6;i++)); do
        tail -n "+$((offset+1))" "$dir/kwin.log" > "$dest/kwin.log"
        if grep -q 'UNITYQT_GEOMETRY ' "$dest/kwin.log"; then break; fi
        sleep 1
    done
    timeout 8 gdbus call --session --dest org.kde.KWin --object-path /Scripting \
        --method org.kde.kwin.Scripting.unloadScript "unityqt-reload-$phase" > "$dest/script-unload.log"
    grep -q 'UNITYQT_GEOMETRY ' "$dest/kwin.log"
}
start_shell() {
    local dest="$1"
    mkdir "$dest"
    env QT_QPA_PLATFORMTHEME=kde "$root/build/standalone/unityqt-shell-probe" \
        "$UNITYQT_STAGE/panel/contents/ui" "$UNITYQT_STAGE/launcher/contents/ui" "$dest" > "$dest/shell.log" 2>&1 &
    pid=$!
    printf '%s\n' "$pid" > "$dest/shell-pid.txt"
    for ((i=0;i<20;i++)); do
        [[ ! -f "$dest/ready" ]] || break
        if ! kill -0 "$pid" 2>/dev/null; then
            local rc=0
            wait "$pid" || rc=$?
            pid=
            printf '%s\n' "$rc" > "$dest/startup-exit-status.txt"
            echo "Standalone shell exited before readiness ($rc)" >&2
            return 1
        fi
        sleep 1
    done
    if [[ ! -f "$dest/ready" ]]; then
        printf 'timeout\n' > "$dest/startup-exit-status.txt"
        return 1
    fi
    awk '$6 ~ /^\/usr\/.*\.so/ {print $6}' "/proc/$pid/maps" | sort -u > "$dest/runtime-library-paths.txt"
    ! grep -Ei '/lib(plasma\.so|plasmaquick\.so|KF6Plasma)' "$dest/runtime-library-paths.txt"
}
stop_shell() {
    local dest="$1" rc=0
    touch "$dest/stop"
    wait "$pid" || rc=$?
    pid=
    printf '%s\n' "$rc" > "$dest/shutdown-status.txt"
    [[ "$rc" == 0 ]]
}
heartbeat() {
    grep 'UNITYQT_FIXTURE_HEARTBEAT' "$dir/fixture.log" | tail -1 | awk '{print $NF}'
}
if [[ "${UNITYQT_APP_GATE:-}" == 1 ]]; then
    # The only launchable fixture is a disposable desktop entry in private XDG.
    python3 - "$root" "$dir" <<'PY'
import hashlib,json,os,pathlib,re,sys
root, evidence=map(pathlib.Path,sys.argv[1:])
apps=pathlib.Path(os.environ["XDG_DATA_HOME"])/"applications"
apps.mkdir(exist_ok=True)
script=root/"tests/config-environment-fixture.py"
target=evidence/"dash-launched-environment.json"
for p in (script,target):
    if not re.fullmatch(r"[/A-Za-z0-9_.-]+",str(p)):
        raise SystemExit("Unsupported qualification fixture path")
(apps/"org.unityqt.dashfixture.desktop").write_text(
    "[Desktop Entry]\nType=Application\nName=UnityQt Qualification Launch\n"
    f"Exec=/usr/bin/python3 {script} {target}\nIcon=utilities-terminal\nStartupNotify=false\n")
expected={k:os.environ.get(k) for k in ("XDG_CONFIG_HOME","XDG_DATA_HOME",
    "DBUS_SESSION_BUS_ADDRESS","WAYLAND_DISPLAY","LD_PRELOAD","UNITYPLASMA_CONFIG_INIT")}
expected["DBUS_SESSION_BUS_ADDRESS"]=hashlib.sha256((expected["DBUS_SESSION_BUS_ADDRESS"] or "").encode()).hexdigest()
(evidence/"dash-expected-environment.json").write_text(json.dumps(expected,indent=2))
PY
    kbuildsycoca6 --noincremental > "$dir/dash-sycoca.log" 2>&1
fi
# Verify actual compositor geometry before starting the candidate.
if [[ "${UNITYQT_NATIVE_MENU_GATE:-}" == 1 ]]; then
    snapshot "$dir/virtual-preflight" virtual-preflight
    python3 "$root/tools/check-virtual-output-preflight.py" "$dir/virtual-preflight" > "$dir/virtual-output-setup.log" 2>&1 || {
        printf '1\n' > "$dir/virtual-output-setup-status.txt"
        exit 1
    }
    printf '0\n' > "$dir/virtual-output-setup-status.txt"
fi
# First shell is ready before we ask the independent app to maximize.
start_shell "$dir/before"
"$root/build/standalone/unityqt-window-fixture" "$dir" > "$dir/fixture.log" 2>&1 &
fixture=$!
printf '%s\n' "$fixture" > "$dir/fixture-pid.txt"
for ((i=0;i<15;i++)); do
    grep -q 'UNITYQT_FIXTURE_HEARTBEAT' "$dir/fixture.log" && break
    kill -0 "$fixture"
    sleep 1
done
grep -q 'UNITYQT_FIXTURE_HEARTBEAT' "$dir/fixture.log"
sleep 2
snapshot "$dir/before" before
python3 "$root/tools/check-standalone.py" "$dir/before" > "$dir/before/check.log" 2>&1
heartbeat > "$dir/before/heartbeat.txt"
stop_shell "$dir/before"
kill -0 "$fixture"
sleep 2
snapshot "$dir/gap" gap
heartbeat > "$dir/gap/heartbeat.txt"
start_shell "$dir/after"
kill -0 "$fixture"
sleep 2
snapshot "$dir/after" after
heartbeat > "$dir/after/heartbeat.txt"
# Report output changes independently of the surface assertions. Keep both
# diagnostics even if one fails, and never accept a changed topology.
output_rc=0
surface_rc=0
python3 "$root/tools/check-standalone-output-continuity.py" "$dir" > "$dir/output-continuity.log" 2>&1 || output_rc=$?
python3 "$root/tools/check-standalone.py" "$dir/after" > "$dir/after/check.log" 2>&1 || surface_rc=$?
printf '%s\n' "$output_rc" > "$dir/output-continuity-status.txt"
[[ "$output_rc" == 0 && "$surface_rc" == 0 ]]
python3 "$root/tools/check-standalone-reload.py" "$dir" > "$dir/reload-check.log" 2>&1
if [[ "${UNITYQT_TASK_GATE:-}" == 1 ]]; then
    # Only commands for the uniquely named disposable fixture, never host windows.
    task_request() {
        local seq="$1" action="$2"
        printf '%s %s\n' "$seq" "$action" > "$dir/after/task-command.tmp"
        mv "$dir/after/task-command.tmp" "$dir/after/task-command.txt"
        for ((i=0;i<5;i++)); do
            [[ ! -s "$dir/after/task-$seq.json" ]] || break
            kill -0 "$pid"
            sleep 1
        done
        [[ -s "$dir/after/task-$seq.json" ]]
    }
    task_request 1 observe
    task_request 2 minimize
    sleep 2
    task_request 3 observe
    task_request 4 activate
    sleep 2
    task_request 5 observe
    snapshot "$dir/task-restored" task-restored
    python3 "$root/tools/check-standalone-tasks.py" "$dir" > "$dir/task-check.log" 2>&1
fi
if [[ "${UNITYQT_APP_GATE:-}" == 1 ]]; then
    dash_request() {
        local seq="$1" action="$2"
        printf '%s %s\n' "$seq" "$action" > "$dir/after/dash-command.tmp"
        mv "$dir/after/dash-command.tmp" "$dir/after/dash-command.txt"
        for ((i=0;i<6;i++)); do
            [[ ! -s "$dir/after/dash-$seq.json" ]] || break
            kill -0 "$pid"
            sleep 1
        done
        [[ -s "$dir/after/dash-$seq.json" ]]
    }
    dash_request 1 open
    sleep 2
    dash_request 2 observe
    dash_request 3 filter
    dash_request 4 observe
    dash_request 5 empty
    dash_request 6 observe
    dash_request 7 filter
    dash_request 8 launch
    for ((i=0;i<10;i++)); do
        [[ ! -s "$dir/dash-launched-environment.json" ]] || break
        kill -0 "$pid"
        sleep 1
    done
    dash_request 9 observe
    awk '$6 ~ /^\/usr\/.*\.so/ {print $6}' "/proc/$pid/maps" | sort -u > "$dir/after/dash-runtime-library-paths.txt"
    ! grep -Ei '/lib(plasma\.so|plasmaquick\.so|KF6Plasma)' "$dir/after/dash-runtime-library-paths.txt"
    python3 "$root/tools/check-standalone-dash.py" "$dir" > "$dir/dash-check.log" 2>&1
fi
if [[ "${UNITYQT_DESKTOP_GATE:-}" == 1 ]]; then
    python3 "$root/tools/check-standalone-desktop.py" "$dir" > "$dir/desktop-check.log" 2>&1
    cmp "$XDG_CONFIG_HOME/unityqt-desktop.ini" "$dir/desktop-settings.ini"
fi
if [[ "${UNITYQT_MENU_GATE:-}" == 1 ]]; then
    # Verify the discovery name is owned by our shell, not another service.
    timeout 8 gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus \
        --method org.freedesktop.DBus.GetConnectionUnixProcessID com.canonical.AppMenu.Registrar > "$dir/menu-registrar-pid.txt"
    python3 - "$dir/menu-registrar-pid.txt" "$pid" <<'PY'
import pathlib,re,sys
m=re.fullmatch(r"\s*\((?:uint32\s+)?(\d+),\)\s*",pathlib.Path(sys.argv[1]).read_text())
assert m and int(m.group(1))==int(sys.argv[2]),"Registrar owner is not the standalone shell"
PY
    # Remove a potential inherited global-menu opt-out only for the fixture.
    # Native QMenuBar export is still determined by the real Qt platform theme.
    env -u KDE_NO_GLOBAL_MENU QT_QPA_PLATFORMTHEME=kde "$root/build/standalone/menu-probe" > "$dir/menu-probe.log" 2>&1 &
    menu_pid=$!
    printf '%s\n' "$menu_pid" > "$dir/after/menu-fixture-pid.tmp"
    mv "$dir/after/menu-fixture-pid.tmp" "$dir/after/menu-fixture-pid.txt"
    wait "$menu_pid"
    menu_pid=
    touch "$dir/after/menu-closed"
    for ((i=0;i<8;i++)); do
        [[ ! -s "$dir/after/menu-closed.json" ]] || break
        kill -0 "$pid"
        sleep 1
    done
    awk '$6 ~ /^\/usr\/.*\.so/ {print $6}' "/proc/$pid/maps" | sort -u > "$dir/after/menu-runtime-library-paths.txt"
    ! grep -Ei '/lib(plasma\.so|plasmaquick\.so|KF6Plasma|taskmanager)' "$dir/after/menu-runtime-library-paths.txt"
    menu_rc=0
    python3 "$root/tools/check-standalone-menu.py" "$dir" > "$dir/menu-check.log" 2>&1 || menu_rc=$?
fi
if [[ "${UNITYQT_TRAY_GATE:-}" == 1 ]]; then
    timeout 8 gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus \
        --method org.freedesktop.DBus.GetConnectionUnixProcessID org.kde.StatusNotifierWatcher > "$dir/tray-watcher-pid.txt"
    timeout 8 gdbus introspect --session --dest org.kde.StatusNotifierWatcher --object-path /StatusNotifierWatcher > "$dir/tray-watcher-introspection.txt"
    env QT_QPA_PLATFORMTHEME=kde QT_LOGGING_RULES='kf.statusnotifieritem.debug=true' "$root/build/standalone/menu-probe" --indicators > "$dir/indicator-probe.log" 2>&1 &
    menu_pid=$!
    printf '%s\n' "$menu_pid" > "$dir/after/tray-fixture-pid.tmp"
    mv "$dir/after/tray-fixture-pid.tmp" "$dir/after/tray-fixture-pid.txt"
    tray_rc=0
    python3 "$root/tools/indicator-probe.py" "$dir" "$menu_pid" > "$dir/tray-watcher-check.log" 2>&1 || tray_rc=$?
    wait "$menu_pid" || tray_rc=1
    menu_pid=
    for ((i=0;i<5;i++)); do
        [[ ! -s "$dir/after/tray-removed.json" ]] || break
        kill -0 "$pid"
        sleep 1
    done
    awk '$6 ~ /^\/usr\/.*\.so/ {print $6}' "/proc/$pid/maps" | sort -u > "$dir/after/tray-runtime-library-paths.txt"
    ! grep -Ei '/lib(plasma\.so|plasmaquick\.so|KF6Plasma|taskmanager)' "$dir/after/tray-runtime-library-paths.txt"
    python3 "$root/tools/check-standalone-tray.py" "$dir" > "$dir/tray-check.log" 2>&1 || tray_rc=$?
fi
if [[ "${UNITYQT_SESSION_CONTROLS_GATE:-}" == 1 ]]; then
    touch "$dir/after/session-controls-request"
    for ((i=0;i<25;i++)); do
        [[ ! -s "$dir/after/session-controls.json" ]] || break
        kill -0 "$pid"
        sleep 1
    done
    python3 "$root/tools/check-standalone-session-controls.py" "$dir" > "$dir/session-controls-check.log" 2>&1
fi
stop_shell "$dir/after"
if [[ "${UNITYQT_TRAY_GATE:-}" == 1 ]]; then
    timeout 8 gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus \
        --method org.freedesktop.DBus.NameHasOwner org.kde.StatusNotifierWatcher > "$dir/tray-watcher-after-stop.txt"
    [[ "$(cat "$dir/tray-watcher-after-stop.txt")" == '(false,)' ]] || tray_rc=1
    printf '%s\n' "$tray_rc" > "$dir/tray-status.txt"
fi
if [[ "${UNITYQT_MENU_GATE:-}" == 1 ]]; then
    timeout 8 gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus \
        --method org.freedesktop.DBus.NameHasOwner com.canonical.AppMenu.Registrar > "$dir/menu-registrar-after-stop.txt"
    [[ "$(cat "$dir/menu-registrar-after-stop.txt")" == '(false,)' ]]
    printf '%s\n' "$menu_rc" > "$dir/menu-status.txt"
fi
if [[ "${UNITYQT_RELEASE_GATE:-}" == 1 ]]; then
    mkdir "$dir/release"
    # Negative direct-session test: release mode must reject a nested login
    # before acquiring the tray or registrar. No real actions are possible.
    release_rc=0
    timeout 5 "$root/build/standalone/unityqt-shell" --unityqt-session \
        "$UNITYQT_STAGE/panel/contents/ui" "$UNITYQT_STAGE/launcher/contents/ui" \
        > "$dir/release/rejected-session.log" 2>&1 || release_rc=$?
    [[ "$release_rc" == 2 ]]
    grep -q UNITYQT_NATIVE_SESSION_ENV_REJECTED "$dir/release/rejected-session.log"
    printf '%s\n' "$release_rc" > "$dir/release/rejected-session-code.txt"
    env QT_QPA_PLATFORMTHEME=kde "$root/build/standalone/unityqt-shell" --isolated-smoke \
        "$UNITYQT_STAGE/panel/contents/ui" "$UNITYQT_STAGE/launcher/contents/ui" \
        > "$dir/release/shell.log" 2>&1 &
    pid=$!
    printf '%s\n' "$pid" > "$dir/release/shell-pid.txt"
    for ((i=0;i<20;i++)); do
        grep -q 'UNITYQT_RELEASE_READY 2 nativeActions false' "$dir/release/shell.log" && break
        kill -0 "$pid"
        sleep 1
    done
    grep -q 'UNITYQT_RELEASE_READY 2 nativeActions false' "$dir/release/shell.log"
    snapshot "$dir/release" release
    heartbeat > "$dir/release/heartbeat.txt"
    awk '$6 ~ /^\/usr\/.*\.so/ {print $6}' "/proc/$pid/maps" | sort -u > "$dir/release/runtime-library-paths.txt"
    if grep -Ei '/lib(plasma\.so|plasmaquick\.so|KF6Plasma|taskmanager)' "$dir/release/runtime-library-paths.txt"; then exit 1; fi
    python3 "$root/tools/check-standalone-release.py" "$dir" > "$dir/release-check.log" 2>&1
    kill "$pid"
    release_rc=0; wait "$pid" || release_rc=$?
    pid=
    printf '%s\n' "$release_rc" > "$dir/release/shutdown-status.txt"
    [[ "$release_rc" == 0 ]]
    for name in org.kde.StatusNotifierWatcher com.canonical.AppMenu.Registrar; do
        value="$(timeout 8 gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus --method org.freedesktop.DBus.NameHasOwner "$name")"
        printf '%s %s\n' "$name" "$value" >> "$dir/release/released-names.txt"
        [[ "$value" == '(false,)' ]]
    done
    printf '0\n' > "$dir/release-status.txt"
fi
kill -0 "$fixture"
touch "$dir/fixture-stop"
wait "$fixture"
fixture=
printf '0\n' > "$dir/reload-status.txt"
# Preserve clean shutdown and both protocol checks even when a gate fails.
[[ "${tray_rc:-0}" == 0 && "${menu_rc:-0}" == 0 ]]
