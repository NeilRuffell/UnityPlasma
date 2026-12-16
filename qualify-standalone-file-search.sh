#!/usr/bin/env bash
# Read-only physical local-file search qualification; operator chooses a harmless file.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]]
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-file-search-XXXXXXXX")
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
        { grep -E 'UNITYQT_(FILE_SEARCH_COMPLETE|FILE_OPEN|RELEASE_READY)' || :; } > "$1"
}
snapshot "$dir/before.log"
printf '%s\n' 'Open Dash, choose Files, and type part of a known filename in Documents or Downloads.' \
    'Open a harmless document/image from the results, close it if desired, and return here.' \
    'If no results appear, return to the terminal.'
read -r -p 'Press Enter after trying file search: ' _
snapshot "$dir/after.log"
[[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]
count() { grep -c "$1" "$2" || :; }
if (( $(count 'UNITYQT_FILE_SEARCH_COMPLETE [1-9]' "$dir/after.log") > $(count 'UNITYQT_FILE_SEARCH_COMPLETE [1-9]' "$dir/before.log") &&
      $(count 'UNITYQT_FILE_OPEN started' "$dir/after.log") > $(count 'UNITYQT_FILE_OPEN started' "$dir/before.log") )); then
    echo "Nonempty local search and native open reported; operator confirms visible result." | tee "$dir/result.txt"
else
    echo "Nonempty search and successful open not both observed." | tee "$dir/result.txt"
    exit 1
fi
