#!/usr/bin/env bash
# In-session integration smoke: no restart, installation, logout or settings changes.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
root=/usr/local/share/unityqt-standalone
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]]
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-release-smoke-XXXXXXXX")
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
session_state() {
    systemctl --user is-active --quiet "$unit"
    "$root/start-session" --check-active
    systemctl --user show plasma-kwin_wayland.service -p MainPID --value
    busctl --user call org.freedesktop.DBus /org/freedesktop/DBus org.freedesktop.DBus GetNameOwner s org.kde.KWin
    busctl --user call org.freedesktop.DBus /org/freedesktop/DBus org.freedesktop.DBus NameHasOwner s org.kde.plasmashell
    busctl --user call org.unityqt.Shell /Shell org.unityqt.Shell Shortcut
    busctl --user call org.unityqt.Shell /Shell org.unityqt.Shell HudShortcut
}
inv=$(systemctl --user show "$unit" -p InvocationID --value)
cat "$root/revision" > "$dir/installed-revision.txt"
session_state > "$dir/before-state.txt"
[[ $(sed -n '4p' "$dir/before-state.txt") == 'b false' ]]
[[ $(sed -n '5p' "$dir/before-state.txt") == 's "Meta"' ]]
[[ $(sed -n '6p' "$dir/before-state.txt") == 's "Alt"' ]]
python3 tools/live-window-snapshot.py "$dir/before-windows.json"
snapshot() {
    journalctl --user --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$inv" |
        { grep -E 'UNITYQT_(DASH_TOGGLE|HUD_TOGGLE|HUD_ACTION_SENT|GLOBAL_MENU_ACTION_SENT|RELEASE_READY|WORKSPACE_ACTION|WALLPAPER_READY)' || :; } > "$1"
}
snapshot "$dir/before.log"
printf '%s\n' 'Check Super toggles Dash, Alt toggles HUD when a menu-exporting app is focused, and Alt+Tab switches windows without opening HUD.' \
    'Switch virtual desktops using your normal touchpad gesture and return; verify desktop background and launcher remain visible.' \
    'Keep existing application windows open throughout.'
read -r -p 'Did all those checks work? Type yes or briefly describe the problem: ' answer
printf '%s\n' "$answer" > "$dir/operator-smoke.txt"
read -r -p 'Did your earlier HUD About action actually open the application dialog? (yes/no/not tested): ' about
printf '%s\n' "$about" > "$dir/operator-hud.txt"
session_state > "$dir/after-state.txt"
cmp -s "$dir/before-state.txt" "$dir/after-state.txt"
[[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]
python3 tools/live-window-snapshot.py "$dir/after-windows.json"
snapshot "$dir/after.log"
python3 - "$dir" <<'PY'
import json,pathlib,sys
p=pathlib.Path(sys.argv[1])
def identities(name):
    return {(x["id"],x["pid"]) for x in json.loads((p/name).read_text())}
assert identities("before-windows.json")<=identities("after-windows.json"),"An existing window was not retained."
before=(p/"before.log").read_text()
after=(p/"after.log").read_text()
assert after.count("UNITYQT_DASH_TOGGLE shortcut true")>=before.count("UNITYQT_DASH_TOGGLE shortcut true")+2,"Dash shortcut pair not observed."
assert after.count("UNITYQT_HUD_TOGGLE shortcut true")>=before.count("UNITYQT_HUD_TOGGLE shortcut true")+2,"HUD shortcut pair not observed."
PY
[[ "${answer,,}" == yes && "${about,,}" == yes ]]
echo "PASS: current-session smoke and operator confirmation; not a logout, stock Plasma, multi-monitor or distribution release test." | tee "$dir/result.txt"
