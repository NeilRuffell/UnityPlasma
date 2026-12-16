#!/usr/bin/env bash
# Observe user-selected wallpaper changes without collecting image paths.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]]
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-wallpaper-XXXXXXXX")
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
        { grep -E 'UNITYQT_WALLPAPER_(MENU|STATE|READY|FALLBACK|LOAD_FAILED|WRITE_FAILED|SELECTION_REJECTED)' || :; } > "$1"
}
snapshot "$dir/before.log"
printf '%s\n' 'Right-click an empty desktop area and select Change Desktop Background.' \
    'Choose an existing local image if desired; otherwise cancel. Check the wallpaper and launcher tint.'
read -r -p 'Press Enter after checking: ' _
snapshot "$dir/after.log"
[[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]
count() { grep -c "$1" "$2" || :; }
if (( $(count 'UNITYQT_WALLPAPER_MENU' "$dir/after.log") <= $(count 'UNITYQT_WALLPAPER_MENU' "$dir/before.log") )); then
    echo "Desktop menu not observed." | tee "$dir/result.txt"
    exit 1
fi
if (( $(count 'UNITYQT_WALLPAPER_STATE true' "$dir/after.log") > $(count 'UNITYQT_WALLPAPER_STATE true' "$dir/before.log") &&
      $(count 'UNITYQT_WALLPAPER_READY' "$dir/after.log") > $(count 'UNITYQT_WALLPAPER_READY' "$dir/before.log") )); then
    echo "Wallpaper selection and image readiness observed." | tee "$dir/result.txt"
else
    echo "Menu opened; new wallpaper readiness not observed (selection may have been cancelled or unchanged)." | tee "$dir/result.txt"
fi
