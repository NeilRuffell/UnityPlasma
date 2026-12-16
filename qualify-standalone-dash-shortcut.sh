#!/usr/bin/env bash
# Read-only physical Dash keyboard-shortcut qualification.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]]
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-dash-shortcut-XXXXXXXX")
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
        { grep -E 'UNITYQT_(DASH_DBUS|DASH_SHORTCUT|DASH_TOGGLE|RELEASE_READY)' || :; } > "$1"
}
snapshot "$dir/before.log"
kreadconfig6 --file kglobalshortcutsrc --group plasmashell --key 'activate application launcher' > "$dir/native-binding-before.txt"
shortcut=$(busctl --user call org.unityqt.Shell /Shell org.unityqt.Shell Shortcut)
printf '%s\n' "$shortcut" | tee "$dir/shortcut.txt"
if [[ "$shortcut" == 's ""' ]]; then
    echo "No keyboard shortcut registered. Testing the standalone D-Bus entry point only."
    busctl --user call org.unityqt.Shell /Shell org.unityqt.Shell ToggleDash
    read -r -p 'If Dash opened, close it with Escape and press Enter here: ' _
else
    echo "Press the reported shortcut to open Dash, then press it again to close Dash."
    read -r -p 'Return here and press Enter: ' _
fi
snapshot "$dir/after.log"
kreadconfig6 --file kglobalshortcutsrc --group plasmashell --key 'activate application launcher' > "$dir/native-binding-after.txt"
cmp -s "$dir/native-binding-before.txt" "$dir/native-binding-after.txt"
[[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]
count() { grep -c "$1" "$2" || :; }
if [[ "$shortcut" == 's ""' ]]; then
    if (( $(count 'UNITYQT_DASH_TOGGLE dbus true' "$dir/after.log") > $(count 'UNITYQT_DASH_TOGGLE dbus true' "$dir/before.log") )); then
        echo "D-Bus toggle observed; keyboard shortcut not qualified." | tee "$dir/result.txt"
        exit 0
    fi
else
    if (( $(count 'UNITYQT_DASH_TOGGLE shortcut true' "$dir/after.log") >= $(count 'UNITYQT_DASH_TOGGLE shortcut true' "$dir/before.log")+2 )); then
        echo "Two keyboard-triggered Dash toggles observed; confirm physical visibility and reported key." | tee "$dir/result.txt"
        exit 0
    fi
fi
echo "Expected Dash toggles not both observed." | tee "$dir/result.txt"
exit 1
