#!/usr/bin/env bash
# Read-only physical window-spread qualification; operator opens and selects a window.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]]
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-window-spread-XXXXXXXX")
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
busctl --user introspect org.kde.KWin.Effect.WindowView1 /org/kde/KWin/Effect/WindowView1 > "$dir/windowview-interface.txt" 2>&1 || :
snapshot() {
    journalctl --user --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$inv" |
        { grep -E 'UNITYQT_(WINDOW_SPREAD_|RELEASE_READY)' || :; } > "$1"
}
snapshot "$dir/before.log"
printf '%s\n' 'Open two windows of the same application on this screen (e.g. Konsole).' \
    'Left-click their grouped launcher icon. Choose a window from the visual spread, if shown.' \
    'If only a text list appears or the effect fails, return to the terminal.'
read -r -p 'Press Enter after trying window spread: ' _
snapshot "$dir/after.log"
[[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]
count() { grep -c "$1" "$2" || :; }
if (( $(count UNITYQT_WINDOW_SPREAD_ACCEPTED "$dir/after.log") > $(count UNITYQT_WINDOW_SPREAD_ACCEPTED "$dir/before.log") )); then
    echo "WindowView D-Bus reply observed; operator must confirm visible spread." | tee "$dir/result.txt"
else
    echo "WindowView activation not accepted; review interface and fallback logs." | tee "$dir/result.txt"
    exit 1
fi
