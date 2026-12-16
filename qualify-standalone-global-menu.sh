#!/usr/bin/env bash
# Read-only physical global-menu qualification; the operator chooses a benign action.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]]
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-global-menu-XXXXXXXX")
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
inv=$(systemctl --user show "$unit" -p InvocationID --value)
[[ -n "$inv" && "$inv" != 00000000000000000000000000000000 ]]
snapshot() {
    journalctl --user --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$inv" |
        { grep -E 'UNITYQT_(MENU_ENDPOINT|MENU_FETCH|MENU_SIGNAL|MENU_LAYOUT_ERROR|MENU_ABOUT_TO_SHOW|GLOBAL_MENU_|NATIVE_MENU_STYLE|NATIVE_MENU_CLICK|RELEASE_READY)' || :; } > "$1"
}
snapshot "$dir/before.log"
printf '%s\n' 'Open a fresh Qt application from Dash (e.g. Konsole). Hover over the panel.' \
    'If its global menu appears, open Help and select About (if present).' \
    'Confirm the About dialog, dismiss it, and return to this terminal.' \
    'If there is no global menu, return without changing settings.'
read -r -p 'Press Enter after trying the menu: ' _
snapshot "$dir/after.log"
[[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]
count() { grep -c "$1" "$2" || :; }
if (( $(count UNITYQT_GLOBAL_MENU_OPEN "$dir/after.log") > $(count UNITYQT_GLOBAL_MENU_OPEN "$dir/before.log") &&
      $(count UNITYQT_GLOBAL_MENU_ACTION_SENT "$dir/after.log") > $(count UNITYQT_GLOBAL_MENU_ACTION_SENT "$dir/before.log") )); then
    echo "Global menu open and event dispatch observed; operator must confirm actual action." | tee "$dir/result.txt"
else
    echo "Global menu open/action not both observed; review endpoint logs." | tee "$dir/result.txt"
    exit 1
fi
