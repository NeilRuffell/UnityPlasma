#!/usr/bin/env bash
# Read-only physical workspace qualification.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]]
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-workspaces-XXXXXXXX")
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
        { grep -E 'UNITYQT_(WORKSPACE_|RELEASE_READY)' || :; } > "$1"
}
snapshot "$dir/before.log"
busctl --user introspect org.kde.KWin /VirtualDesktopManager > "$dir/interface.txt" 2>&1 || :
busctl --user get-property org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager count | tee "$dir/before-count.txt"
busctl --user get-property org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager current > "$dir/before-current.txt"
printf '%s\n' 'Click the numbered workspace icon above Trash.' \
    'If you have only one workspace, you may explicitly choose Add Workspace (this persists in your KDE desktop settings).' \
    'Switch to another workspace, then use the same icon to return to this terminal workspace.'
read -r -p 'Press Enter when back in the original workspace: ' _
busctl --user get-property org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager count > "$dir/after-count.txt"
busctl --user get-property org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager current > "$dir/after-current.txt"
snapshot "$dir/after.log"
[[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]
count() { grep -c "$1" "$2" || :; }
baseline=$(awk '/UNITYQT_WORKSPACE_STATE / {n=$3} END {print n}' "$dir/before.log")
if (( $(count 'UNITYQT_WORKSPACE_ACTION "switch"' "$dir/after.log") >= $(count 'UNITYQT_WORKSPACE_ACTION "switch"' "$dir/before.log")+2 )) &&
    [[ -n "$baseline" ]] && cmp -s "$dir/before-current.txt" "$dir/after-current.txt" &&
    tail -n "+$(( $(wc -l < "$dir/before.log")+1 ))" "$dir/after.log" |
        awk -v baseline="$baseline" '/UNITYQT_WORKSPACE_STATE / {if ($3!=baseline) away=1; last=$3} END {exit !(away && last==baseline)}'; then
    echo "PASS: native workspace switched away and back; original desktop ID restored." | tee "$dir/result.txt"
else
    echo "Two native workspace switch replies not observed (possibly no second workspace)." | tee "$dir/result.txt"
    exit 1
fi
