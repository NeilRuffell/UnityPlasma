#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
root="$PWD"
mkdir -p evidence sandbox
prefix=standalone
if [[ "${UNITYQT_RELOAD_GATE:-}" == 1 ]]; then prefix=standalone-reload; fi
if [[ "${UNITYQT_TASK_GATE:-}" == 1 ]]; then prefix=standalone-tasks; fi
if [[ "${UNITYQT_APP_GATE:-}" == 1 ]]; then prefix=standalone-dash; fi
if [[ "${UNITYQT_DESKTOP_GATE:-}" == 1 ]]; then prefix=standalone-desktop; fi
if [[ "${UNITYQT_MENU_GATE:-}" == 1 ]]; then prefix=standalone-menu; fi
if [[ "${UNITYQT_TRAY_GATE:-}" == 1 ]]; then prefix=standalone-tray; fi
if [[ "${UNITYQT_TRAY_ACTION_GATE:-}" == 1 ]]; then prefix=standalone-tray-actions; fi
if [[ "${UNITYQT_TRAY_SIGNAL_GATE:-}" == 1 ]]; then prefix=standalone-tray-signals; fi
if [[ "${UNITYQT_MENU_SIGNAL_GATE:-}" == 1 ]]; then prefix=standalone-menu-signals; fi
if [[ "${UNITYQT_NATIVE_MENU_GATE:-}" == 1 ]]; then prefix=standalone-native-controls; fi
if [[ "${UNITYQT_TRAY_CONTROLS_GATE:-}" == 1 ]]; then prefix=standalone-tray-controls; fi
if [[ "${UNITYQT_SESSION_CONTROLS_GATE:-}" == 1 ]]; then prefix=standalone-session-controls; fi
if [[ "${UNITYQT_RELEASE_GATE:-}" == 1 ]]; then prefix=standalone-release; fi
dir="$(mktemp -d "$root/evidence/$prefix-XXXXXXXX")"
stage="$(mktemp -d "$root/sandbox/standalone-XXXXXXXX")"
archive="$HOME/unityplasma-${dir##*/}.zip"
finish() {
    rc=$?
    trap - EXIT
    printf '%s\n' "$rc" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib,sys,zipfile
p=pathlib.Path(sys.argv[1])
with zipfile.ZipFile(sys.argv[2],"x",compression=zipfile.ZIP_DEFLATED) as z:
    for f in sorted(p.rglob("*")):
        if f.is_file() and not f.is_symlink(): z.write(f,f.relative_to(p))
PY
    printf 'Evidence: %s\n' "$archive"
    exit "$rc"
}
trap finish EXIT
{ git rev-parse HEAD; git status --short; dpkg-query -W kwin-wayland qt6-declarative-dev; dpkg-query -W '*layershellqt*' plasma-wayland-protocols libwayland-dev libwayland-bin libkf6service-dev libkf6kio-dev || true; } > "$dir/environment.txt" 2>&1
cmake -S . -B build/standalone -DUNITY_STANDALONE_TEST=ON > "$dir/configure.log" 2>&1
cmake --build build/standalone --target unityqt-shell-probe unityqt-window-fixture launcher-art menu-probe -j2 > "$dir/build.log" 2>&1
if [[ "${UNITYQT_RELEASE_GATE:-}" == 1 ]]; then
    cmake --build build/standalone --target unityqt-shell -j2 >> "$dir/build.log" 2>&1
    ldd build/standalone/unityqt-shell > "$dir/release-linkage.txt"
    if grep -Ei 'lib(plasma\.so|plasmaquick\.so|KF6Plasma|taskmanager)' "$dir/release-linkage.txt"; then exit 1; fi
    # Qualification-only protocol and command-file symbols must not leak.
    strings build/standalone/unityqt-shell > "$dir/release-strings.tmp"
    if grep -E 'UNITYQT_NESTED_INPUT_BOUND|task-command.txt|dash-command.txt|session-controls-request|org_kde_kwin_fake_input' "$dir/release-strings.tmp" > "$dir/release-forbidden-symbols.txt"; then
        rm "$dir/release-strings.tmp"; exit 1
    fi
    rm "$dir/release-strings.tmp"
fi
ldd build/standalone/unityqt-shell-probe > "$dir/linkage.txt"
if grep -Ei 'lib(plasma\.so|plasmaquick\.so|KF6Plasma)' "$dir/linkage.txt"; then exit 1; fi
theme="$(kreadconfig6 --file kdeglobals --group Icons --key Theme --default breeze)"
python3 tools/stage-panel.py "$stage/panel" > "$dir/panel-stage.log" 2>&1
# The standalone panel shares WindowControls.qml with the original fixture.
python3 tools/stage-window-art.py "$stage/panel" "$dir/window-art" > "$dir/window-art-stage.log" 2>&1
python3 tools/stage-launcher.py "$stage/reference" "$stage/launcher" > "$dir/launcher-stage.log" 2>&1
env QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=1 build/standalone/launcher-art \
    "$stage/launcher/contents/ui/generated" "$theme" > "$dir/art.log" 2>&1
# Only independent rendering files used by this first gate. No widget host,
# task/session backend, or native power dispatch in the staged UI.
rm "$stage/panel/contents/ui/SessionControls.qml" "$stage/panel/contents/ui/SessionBackend.qml"
cp standalone/StandalonePanel.qml "$stage/panel/contents/ui/"
cp standalone/StandaloneLauncher.qml standalone/LauncherMediaPlayers.qml standalone/StandaloneDash.qml "$stage/launcher/contents/ui/"
export UNITYQT_EVIDENCE="$dir" UNITYQT_STAGE="$stage"
export UNITY_HOST_BUS="${DBUS_SESSION_BUS_ADDRESS:-}"
host_socket="${WAYLAND_DISPLAY:?Run from your current Wayland desktop}"
[[ "$host_socket" == /* ]] || host_socket="$XDG_RUNTIME_DIR/$host_socket"
[[ -S "$host_socket" ]]
export UNITYQT_HOST_SOCKET="$(realpath "$host_socket")"
export XDG_CONFIG_HOME="$stage/config" XDG_DATA_HOME="$stage/data" XDG_CACHE_HOME="$stage/cache" XDG_STATE_HOME="$stage/state"
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME" "$XDG_STATE_HOME"
if [[ "${UNITYQT_DESKTOP_GATE:-}" == 1 ]]; then
    # Pinned historical asset is used only for this isolated qualification.
    python3 tools/stage-xenial-wallpaper.py "$stage" "$dir" > "$dir/wallpaper-stage.log" 2>&1
    cp standalone/StandaloneDesktop.qml "$stage/launcher/contents/ui/"
    printf '[Desktop]\nWallpaper=%s\n' "$stage/wallpaper-payload/usr/share/backgrounds/warty-final-ubuntu.png" > "$XDG_CONFIG_HOME/unityqt-desktop.ini"
    cp "$XDG_CONFIG_HOME/unityqt-desktop.ini" "$dir/desktop-settings.ini"
fi
# Fractional scale is set by the nested compositor's --scale option.
# Do not multiply compositor DPR again through Qt's global scale override.
export QT_SCALE_FACTOR_ROUNDING_POLICY=PassThrough
unset QT_SCALE_FACTOR QT_SCREEN_SCALE_FACTORS QT_DEVICE_PIXEL_RATIO SESSION_MANAGER LD_PRELOAD UNITYPLASMA_CONFIG_INIT KWIN_WAYLAND_NO_PERMISSION_CHECKS
dbus-run-session -- bash tools/standalone-session.sh > "$dir/session.log" 2>&1
