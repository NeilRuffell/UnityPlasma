#!/usr/bin/env bash
# Observe overlay dismissal by normal native virtual desktop switching.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]]
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-overlay-desktop-XXXXXXXX")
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
current() { busctl --user get-property org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager current; }
original=$(current)
snapshot() {
    journalctl --user --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$inv" |
        { grep -E 'UNITYQT_(OVERLAY_DESKTOP_DISMISS|WORKSPACE_STATE|DASH_TOGGLE|HUD_TOGGLE)' || :; } > "$1"
}
snapshot "$dir/before.log"
printf '%s\n' 'Open Dash with Super, then switch virtual desktops using your touchpad. Dash should close. Return to the original desktop.' \
    'Focus an application, open HUD with Alt, switch desktops using touchpad. HUD should close. Return to the original desktop.'
read -r -p 'Did both close automatically? Type yes or describe the problem: ' answer
printf '%s\n' "$answer" > "$dir/operator.txt"
snapshot "$dir/after.log"
[[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]
[[ $(current) == "$original" ]]
count() { grep -c "$1" "$2" || :; }
for mode in dash hud; do
    (( $(count "UNITYQT_OVERLAY_DESKTOP_DISMISS $mode" "$dir/after.log") > $(count "UNITYQT_OVERLAY_DESKTOP_DISMISS $mode" "$dir/before.log") ))
done
[[ "${answer,,}" == yes ]]
echo "PASS: Dash and HUD dismissed on native desktop switches; original desktop restored." | tee "$dir/result.txt"
