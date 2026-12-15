#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
historical_wallpaper=0
historical_fonts=0
for option in "$@"; do
    case "$option" in
        --xenial-wallpaper) historical_wallpaper=1 ;;
        --xenial-fonts) historical_fonts=1 ;;
        *) printf 'Usage: bash preview.sh [--xenial-wallpaper] [--xenial-fonts]\n' >&2; exit 2 ;;
    esac
done
mkdir -p evidence sandbox
dir="$(mktemp -d "$PWD/evidence/preview-XXXXXXXX")"
archive="$HOME/unityplasma-${dir##*/}.zip"
finish() {
    status=$?
    trap - EXIT INT TERM
    printf '%s\n' "$status" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib, sys, zipfile
root = pathlib.Path(sys.argv[1])
with zipfile.ZipFile(sys.argv[2], "x", compression=zipfile.ZIP_DEFLATED) as z:
    for p in sorted(root.rglob("*")):
        if p.is_file() and not p.is_symlink():
            z.write(p, p.relative_to(root))
PY
    printf '\nEvidence: %s\n' "$archive"
    exit "$status"
}
trap finish EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
assets_dir="$(mktemp -d "$PWD/sandbox/preview-assets-XXXXXXXX")"
{ git rev-parse HEAD; git status --short; date -Is; dpkg-query -W plasma-workspace kwin-wayland qt6-declarative-dev; } > "$dir/environment.txt" 2>&1
dpkg-query -W kde-spectacle spectacle > "$dir/spectacle-package.txt" 2>&1 || true
export UNITY_HOST_WAYLAND_SOCKET=""
if [[ -n "${WAYLAND_DISPLAY:-}" && -n "${XDG_RUNTIME_DIR:-}" ]]; then
    case "$WAYLAND_DISPLAY" in
        /*) host_socket="$WAYLAND_DISPLAY" ;;
        *) host_socket="$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ;;
    esac
    if [[ -S "$host_socket" ]]; then
        UNITY_HOST_WAYLAND_SOCKET="$(realpath -e "$host_socket")"
    fi
fi
printf 'Preview logs: %s\n' "$dir"
printf 'Building and staging a disposable nested Wayland desktop. No installation.\n'
wallpaper_script=""
if [[ "$historical_wallpaper" == 1 ]]; then
    python3 tools/stage-xenial-wallpaper.py "$assets_dir" "$dir" > "$dir/wallpaper-stage.log" 2>&1
    wallpaper_script="$assets_dir/xenial-wallpaper.js"
fi
font_dir=""
if [[ "$historical_fonts" == 1 ]]; then
    python3 tools/stage-xenial-fonts.py "$assets_dir" "$dir" > "$dir/font-stage.log" 2>&1
    font_dir="$assets_dir/historical-fonts"
fi
bash build.sh > "$dir/build.log" 2>&1
python3 tools/stage-launcher.py "$assets_dir/reference" "$assets_dir/launcher-package" > "$dir/reference.log" 2>&1
cp "$assets_dir/reference/asset-manifest.json" "$dir/launcher-asset-manifest.json"
theme="$(kreadconfig6 --file kdeglobals --group Icons --key Theme --default breeze)"
printf '%s\n' "$theme" > "$dir/launcher-icon-theme.txt"
env QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=1 ./build/launcher-art "$assets_dir/launcher-package/contents/ui/generated" "$theme" > "$dir/art.log" 2>&1
sha256sum "$assets_dir/launcher-package/contents/ui/generated/"*.png > "$dir/generated-art.sha256"
printf 'One startup screenshot will be attempted inside nested KWin. Keep the disposable fixture visible initially.\n'
printf 'Close the nested KWin window or press Ctrl+C in this terminal to exit.\n'
printf 'Session-menu power actions are intercepted; other applications are not sandboxed.\n'
# Exclude qualification-only mode variables inherited from a caller.
env -u UNITY_OUTPUT_PROBE -u UNITY_DASH_PROBE -u UNITY_PIN_PROBE -u UNITY_TASK_PROBE \
    -u UNITY_GROUP_PROBE -u UNITY_WINDOW_PROBE -u UNITY_CONTROL_PROBE \
    -u UNITY_MENU_PROBE -u UNITY_INDICATOR_PROBE -u UNITY_SESSION_PROBE \
    UNITY_PREVIEW=1 UNITY_PREVIEW_PROBE="$PWD/build/menu-probe" \
    UNITY_PREVIEW_WALLPAPER_SCRIPT="$wallpaper_script" \
    UNITY_PREVIEW_FONT_DIR="$font_dir" \
    UNITY_LAUNCHER_PACKAGE="$assets_dir/launcher-package" \
    bash qualify-native.sh "$dir/native"
