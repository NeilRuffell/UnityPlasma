#!/usr/bin/env bash
# Run from the active UnityQt session. One ZIP includes the guarded update,
# disposable five-scale fixture and physical operator observations. Never
# modify existing desktop files; only the operator handles named test items.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]] || { echo "Run inside UnityQt."; exit 1; }
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-functional-desktop-XXXXXXXX")
archive="$HOME/unityplasma-${dir##*/}.zip"
finish() {
    rc=$?
    trap - EXIT
    printf '%s\n' "$rc" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib,sys,zipfile
p=pathlib.Path(sys.argv[1])
with zipfile.ZipFile(sys.argv[2],"x",compression=zipfile.ZIP_DEFLATED) as z:
    for f in sorted(p.rglob("*")):
        if f.is_file() and not f.is_symlink(): z.write(f,f.relative_to(p))
PY
    echo "Evidence: $archive"
    exit "$rc"
}
trap finish EXIT
trap 'exit 130' INT
{ git rev-parse HEAD; git status --porcelain --untracked-files=no; dpkg-query -W kwin-wayland qt6-base-dev libkf6kio-dev || :; } > "$dir/environment.txt"
# Compile/run the isolated fixture before touching the live shell.
cmake -S . -B build/standalone -DUNITY_STANDALONE_TEST=ON > "$dir/configure.log" 2>&1
cmake --build build/standalone --target desktop-files-test -j2 > "$dir/build.log" 2>&1
rc=0
for scale in 1 1.25 1.5 1.75 2; do
    dbus-run-session -- env QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=$scale QT_QUICK_BACKEND=software \
      build/standalone/desktop-files-test "$PWD/standalone/StandaloneDesktop.qml" > "$dir/fixture-$scale.log" 2>&1 || rc=1
done
grep -h '^RESULT' "$dir"/fixture-*.log | tee "$dir/fixture-summary.txt" || :
(( rc == 0 )) || { echo "Disposable fixture failed; live shell unchanged."; exit 1; }
# Existing exact guard, rollback and KWin/window continuity checks.
bash update-standalone.sh 2>&1 | tee "$dir/update.log" || {
    previous=$(sed -n 's/^Evidence: //p' "$dir/update.log" | tail -1)
    [[ -f "$previous" ]] && mv "$previous" "$dir/guarded-update.zip"
    exit 1
}
previous=$(sed -n 's/^Evidence: //p' "$dir/update.log" | tail -1)
[[ -f "$previous" ]] && mv "$previous" "$dir/guarded-update.zip"
[[ $(cat /usr/local/share/unityqt-standalone/revision) == "$(git rev-parse HEAD)" ]]
inv=$(systemctl --user show "$unit" -p InvocationID --value)
desktop=$(xdg-user-dir DESKTOP)
[[ -n "$desktop" && -d "$desktop" ]] || { echo "Configured XDG Desktop directory does not exist."; exit 1; }
# Unique test items only; no automated deletion of real files. Existing user
# content is not copied into the evidence, and no existing item is changed.
fixture=$(mktemp -d "$desktop/UnityQt-test-XXXXXXXX")
sample=$(mktemp "$desktop/UnityQt-test-XXXXXXXX.txt")
printf 'UnityQt physical qualification\n' > "$sample"
printf 'UnityQt disposable drag fixture\n' > "$fixture/drag-test.txt"
printf '\nUse only these two NEW test items:\n  %s\n  %s\n\n' "${fixture##*/}" "${sample##*/}"
cat <<'CHECK'
1. Confirm the two new icons and any existing icons appear; use Ctrl+click,
   rubber-band selection, then drag the test text icon to an empty position.
   Double-click the text icon and the folder to verify default apps open.
2. Use the test text icon's right-click menu: Open With, Properties, Rename
   (keep the UnityQt-test prefix), Copy, then Paste into the test folder.
   Cut/paste the test copy back or use Dolphin drag-and-drop. Trash ONLY
   test copies or the test text file after confirming the native dialog.
3. On blank desktop, check Create Folder and Create Document (cancel or
   create only uniquely named test items), Paste, Arrange Icons and Open
   Desktop Folder. Right-click Change Desktop Background, then cancel.
   Verify launcher/panel clearance and wallpaper/tint are unchanged.
CHECK
read -r -p 'Did all three groups work? [yes / describe failures]: ' answer
printf '%s\n' "$answer" > "$dir/operator.txt"
journalctl --user --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$inv" |
    grep -E 'UNITYQT_(DESKTOP_FILES_READY|DESKTOP_ITEM_MENU|WALLPAPER_MENU|DESKTOP_POSITION_SAVE_FAILED|RELEASE_READY)' > "$dir/shell.log" || :
[[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]
grep -q UNITYQT_DESKTOP_FILES_READY "$dir/shell.log"
grep -q UNITYQT_DESKTOP_ITEM_MENU "$dir/shell.log"
grep -q UNITYQT_WALLPAPER_MENU "$dir/shell.log"
! grep -q UNITYQT_DESKTOP_POSITION_SAVE_FAILED "$dir/shell.log"
[[ "$answer" == yes ]]
echo "Physical operator checks PASS; disposable items may be moved to Trash manually." | tee "$dir/result.txt"
