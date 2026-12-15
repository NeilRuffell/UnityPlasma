#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p evidence sandbox
dir="$(mktemp -d "$PWD/evidence/preview-XXXXXXXX")"
assets_dir="$(mktemp -d "$PWD/sandbox/preview-assets-XXXXXXXX")"
printf 'Preview logs: %s\n' "$dir"
printf 'Building and staging a disposable nested Wayland desktop. No installation.\n'
bash build.sh > "$dir/build.log" 2>&1
python3 tools/stage-launcher.py "$assets_dir/reference" "$assets_dir/launcher-package" > "$dir/reference.log" 2>&1
theme="$(kreadconfig6 --file kdeglobals --group Icons --key Theme --default breeze)"
env QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=1 ./build/launcher-art "$assets_dir/launcher-package/contents/ui/generated" "$theme" > "$dir/art.log" 2>&1
printf 'Close the nested KWin window or press Ctrl+C in this terminal to exit.\n'
printf 'Session-menu power actions are intercepted; other applications are not sandboxed.\n'
# Exclude qualification-only mode variables inherited from a caller.
env -u UNITY_OUTPUT_PROBE -u UNITY_DASH_PROBE -u UNITY_PIN_PROBE -u UNITY_TASK_PROBE \
    -u UNITY_GROUP_PROBE -u UNITY_WINDOW_PROBE -u UNITY_CONTROL_PROBE \
    -u UNITY_MENU_PROBE -u UNITY_INDICATOR_PROBE -u UNITY_SESSION_PROBE \
    UNITY_PREVIEW=1 UNITY_PREVIEW_PROBE="$PWD/build/menu-probe" \
    UNITY_LAUNCHER_PACKAGE="$assets_dir/launcher-package" \
    bash qualify-native.sh "$dir/native"
