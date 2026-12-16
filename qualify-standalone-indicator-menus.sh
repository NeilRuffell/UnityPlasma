#!/usr/bin/env bash
# Read-only physical indicator menu qualification.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]]
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-indicator-menus-XXXXXXXX")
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
        { grep -E 'UNITYQT_(INDICATOR_|NATIVE_INDICATOR_MENU|RELEASE_READY)' || :; } > "$1"
}
snapshot "$dir/before.log"
printf '%s\n' 'Open the network, audio, Bluetooth, battery and clock menus if available.' \
    'Look at connection details, microphone controls and battery information.' \
    'Do not change settings unless you want to; dismiss them and return here.'
read -r -p 'Press Enter after checking the menus: ' _
snapshot "$dir/after.log"
[[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]
count() { grep -c "$1" "$2" || :; }
if (( $(count 'UNITYQT_NATIVE_INDICATOR_MENU "audio"' "$dir/after.log") > $(count 'UNITYQT_NATIVE_INDICATOR_MENU "audio"' "$dir/before.log") &&
      $(count 'UNITYQT_NATIVE_INDICATOR_MENU "network"' "$dir/after.log") > $(count 'UNITYQT_NATIVE_INDICATOR_MENU "network"' "$dir/before.log") &&
      $(count 'UNITYQT_NATIVE_INDICATOR_MENU "battery"' "$dir/after.log") > $(count 'UNITYQT_NATIVE_INDICATOR_MENU "battery"' "$dir/before.log") )); then
    echo "Audio, network and power menus opened; review available detail and input state logs." | tee "$dir/result.txt"
else
    echo "Not all expected menus opened; review evidence." | tee "$dir/result.txt"
    exit 1
fi
