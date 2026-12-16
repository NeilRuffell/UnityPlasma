#!/usr/bin/env bash
# Physical qualification of maximized-window drag-to-restore from the top panel.
# Run inside the live UnityQt session after update-standalone.sh. No input is
# injected; the operator performs the gestures. Evidence: KWin plugin journal
# (compositor-owned pointer/frame/restore values), shell journal, a read-only
# KWin scripting snapshot and operator answers.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]] || { echo "Run inside the UnityQt session." >&2; exit 1; }
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-panel-drag-XXXXXXXX")
archive="$HOME/unityplasma-${dir##*/}.zip"
finish() {
    rc=$?
    trap - EXIT
    printf '%s\n' "$rc" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib,sys,zipfile
with zipfile.ZipFile(sys.argv[2],"x",compression=zipfile.ZIP_DEFLATED) as z:
    for p in sorted(pathlib.Path(sys.argv[1]).iterdir()):
        if p.is_file(): z.write(p,p.name)
PY
    echo "Evidence: $archive"
    exit "$rc"
}
trap finish EXIT
plugin="$(qtpaths6 --query QT_INSTALL_PLUGINS)/kwin/plugins/unityqt-window-drag.so"
{
    git rev-parse HEAD; git status --porcelain --untracked-files=no
    cat /usr/local/share/unityqt-standalone/revision
    dpkg-query -W kwin-wayland kwin-dev qt6-base-dev 2>&1 || :
    sha256sum "$plugin" 2>&1 || :
    busctl --user get-property org.kde.KWin /Plugins org.kde.KWin.Plugins LoadedPlugins 2>&1 || :
} > "$dir/environment.txt"
# Offscreen fixture on the host Qt (evidence level: fixture, not compositor).
cmake -S . -B build/standalone -DUNITY_STANDALONE_TEST=ON > "$dir/fixture-configure.log" 2>&1
cmake --build build/standalone --target panel-drag-test -j2 > "$dir/fixture-build.log" 2>&1
mkdir -p sandbox
fixture=$(mktemp -d "$PWD/sandbox/panel-drag-fixture-XXXXXXXX")
cp containments/panel/contents/ui/PanelSurface.qml containments/panel/contents/ui/WindowControls.qml standalone/StandalonePanel.qml "$fixture/"
fixture_rc=0
for scale in 1 1.25 1.5 1.75 2; do
    env QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=$scale build/standalone/panel-drag-test "$fixture" > "$dir/fixture-$scale.log" 2>&1 || fixture_rc=1
done
grep -h '^RESULT' "$dir"/fixture-*.log | tee "$dir/fixture-summary.txt"
rm -rf "$fixture"
(( fixture_rc == 0 )) || { echo "Offscreen fixture failed; see fixture-*.log" | tee "$dir/result.txt"; exit 1; }
inv=$(systemctl --user show "$unit" -p InvocationID --value)
start=$(date '+%Y-%m-%d %H:%M:%S')
shell_log() {
    journalctl --user --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$inv" |
        { grep -E 'UNITYQT_(PANEL_DRAG|RELEASE_READY|GLOBAL_MENU|INDICATOR)' || :; } > "$1"
}
shell_log "$dir/shell-before.log"
if ! grep -q UNITYQT_PANEL_DRAG_AVAILABLE "$dir/shell-before.log"; then
    echo "Panel drag is not available in the running shell (plugin not loaded); see shell-before.log." | tee "$dir/result.txt"
    exit 1
fi
cat <<'EOF'
Use an ordinary application window (e.g. Dolphin or Kate). Before each gesture
make sure it is the active window and maximized.

 1. Press and hold the left button on the empty title area of the top panel
    (not on a menu entry, window button, indicator or tray icon) and drag down
    out of the panel without releasing. The window should restore to its
    previous size and follow the pointer. Move it around, then release.
 2. Maximize the window again and repeat step 1, starting further left or
    right on the panel. Release normally.
 3. Maximize again and start the same drag, then press Escape before
    releasing. KWin should cancel the move and the window should return to
    maximized. Release the button.
 4. With the window maximized, click one global-menu entry and one indicator;
    both menus should open as before. Close them.
EOF
read -r -p 'Press Enter when all four steps are done: ' _
ask() { local a; read -r -p "$1 [yes / describe the problem]: " a; printf '%s' "$a"; }
continuous=$(ask 'Did the window follow the pointer continuously, with no pointer jump and no second press needed?')
restored=$(ask 'Did the window restore to its previous (non-maximized) size?')
escape=$(ask 'Did Escape cancel the move and return the window to maximized?')
controls=$(ask 'Did the global menu and indicator still open normally, with no stuck panel state?')
python3 - "$dir/operator.json" "$continuous" "$restored" "$escape" "$controls" <<'PY'
import json,sys
keys=("continuous","restored-size","escape","controls")
json.dump(dict(zip(keys,sys.argv[2:])),open(sys.argv[1],"w"),indent=2)
PY
shell_log "$dir/shell-after.log"
# Only lines produced during this test.
tail -n +"$(( $(wc -l < "$dir/shell-before.log") + 1 ))" "$dir/shell-after.log" > "$dir/shell.log"
journalctl --user --no-pager -o cat -u plasma-kwin_wayland.service --since "$start" |
    { grep -E 'UNITYQT_KWIN_DRAG' || :; } > "$dir/kwin.log"
python3 tools/live-panel-drag-snapshot.py "$dir/snapshot.json" > "$dir/snapshot.log" 2>&1
[[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]] || { echo "Shell restarted during the test." | tee -a "$dir/result.txt"; exit 1; }
python3 tools/check-panel-drag.py "$dir"
