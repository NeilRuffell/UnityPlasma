#!/usr/bin/env bash
# Physical HUD qualification using a user-selected benign menu action.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]]
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-hud-XXXXXXXX")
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
snapshot() {
    journalctl --user --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$inv" |
        { grep -E 'UNITYQT_(HUD_|GLOBAL_MENU_ACTION_SENT|RELEASE_READY)' || :; } > "$1"
}
snapshot "$dir/before.log"
shortcut=$(busctl --user call org.unityqt.Shell /Shell org.unityqt.Shell HudShortcut)
printf '%s\n' "$shortcut" | tee "$dir/shortcut.txt"
if [[ "$shortcut" == 's ""' ]]; then
    echo "No free native HUD shortcut. Will open HUD using its D-Bus action."
    read -r -p 'Press Enter, then within 4 seconds focus an app exposing its global menu (e.g. Dolphin): ' _
    sleep 4
    [[ $(busctl --user call org.unityqt.Shell /Shell org.unityqt.Shell ToggleHud) == "b true" ]]
else
    echo 'Focus a window exposing its global menu (e.g. Dolphin); press the reported HUD shortcut.'
fi
echo 'Type About, select a benign About application action if present, and verify the dialog appears.'
echo 'Dismiss the dialog/HUD and return here; never select a destructive action for this test.'
read -r -p 'Press Enter after testing: ' _
snapshot "$dir/after.log"
[[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]
count() { grep -c "$1" "$2" || :; }
if (( $(count 'UNITYQT_HUD_ACTION_SENT' "$dir/after.log") > $(count 'UNITYQT_HUD_ACTION_SENT' "$dir/before.log") )); then
    echo "Native menu action sent from HUD; operator must confirm actual application result." | tee "$dir/result.txt"
else
    echo "No HUD menu action observed; inspect target/shortcut results." | tee "$dir/result.txt"
    exit 1
fi
