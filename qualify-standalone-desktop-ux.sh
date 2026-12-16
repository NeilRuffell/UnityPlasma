#!/usr/bin/env bash
# Run from the active UnityQt session. One ZIP includes the guarded update,
# disposable five-scale fixture and physical operator observations. Never
# modify existing desktop files; only the operator handles named test items.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]] || { echo "Run inside UnityQt."; exit 1; }
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-desktop-ux-XXXXXXXX")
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
    dbus-run-session -- env UNITY_DESKTOP_CAPTURE="$dir/desktop-$scale.png" QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=$scale QT_QUICK_BACKEND=software \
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
ask() {
    local answer
    read -r -p "$2 [yes / describe problems]: " answer
    printf '%s: %s\n' "$1" "$answer" | tee -a "$dir/operator.txt"
    [[ "$answer" == yes ]] || failed=1
}
failed=0
cat <<'CHECK'
Select ONLY the new test text icon. Ctrl+C, Ctrl+V twice on the desktop.
Expect two automatically numbered copies, no rename question and no copy
progress window for these tiny files. Do NOT use Undo or rename yet.
CHECK
ask copies 'Did both copy interactions work without needless dialogs?'
# Original and two auto-named copies must exist and preserve the payload.
python3 - "$sample" <<'PYTEST' > "$dir/duplicate-files.txt"
import pathlib,sys
p=pathlib.Path(sys.argv[1])
copies=[p.with_name(p.stem+f" ({i})"+p.suffix) for i in (1,2)]
for f in [p,*copies]:
    print(f.name, f.is_file() and f.read_bytes()==p.read_bytes())
PYTEST
if grep -q 'False' "$dir/duplicate-files.txt"; then failed=1; fi
echo "Now select the ORIGINAL test text icon and try Ctrl+D, then Ctrl+Z (undo)."
ask undo 'Did Duplicate and Undo work?'
cat <<'CHECK'
Use Ctrl+click, live rubber-band selection, keyboard arrows and type-ahead.
Move the test icons together to empty space; open the text file and folder
using the system click setting. Check selection, hover, labels and icon clarity.
Use the blank desktop menu to check icon size, sorting, hidden files and
previews (restore your original options). Verify panel/launcher clearance.
CHECK
ask interaction 'Do icons and selection behave and look like a normal desktop?'
cat <<'CHECK'
On a test copy: F2 rename (keep the UnityQt-test prefix), Properties, Open With.
Copy into the new test folder via Dolphin; cut/paste back, and drag a disposable
test file from Dolphin onto the desktop and back. Trash ONLY a test copy.
Check new-folder and document template menus (cancel or use unique test names).
CHECK
ask native 'Did native menus, keyboard shortcuts, Dolphin transfers and Trash work?'
trashSample=$(mktemp "$desktop/UnityQt-trash-test-XXXXXXXX.txt")
printf 'UnityQt disposable launcher Trash test\n' > "$trashSample"
echo "Drag ONLY ${trashSample##*/} onto the launcher Trash icon, then confirm."
ask launcher-trash 'Did the launcher accept the file and move it to Trash?'
for _ in {1..30}; do [[ -e "$trashSample" ]] || break; sleep 0.2; done
if [[ -e "$trashSample" ]]; then echo "FAIL: launcher Trash fixture still exists" | tee "$dir/launcher-trash.txt"; failed=1
else echo "PASS: launcher Trash fixture removed from Desktop" | tee "$dir/launcher-trash.txt"; fi
cat <<'CHECK'
Open Desktop Folder; open Change Desktop Background and cancel. Check wallpaper,
tint and ordinary app windows remain intact. Report any other polish defects.
CHECK
ask polish 'Is this desktop experience acceptable for further integration?'
journalctl --user --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$inv" |
    grep -E 'UNITYQT_(DESKTOP_FILES_READY|DESKTOP_ITEM_MENU|WALLPAPER_MENU|DESKTOP_POSITION_SAVE_FAILED|RELEASE_READY)' > "$dir/shell.log" || :
[[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]
grep -q UNITYQT_DESKTOP_FILES_READY "$dir/shell.log"
grep -q UNITYQT_DESKTOP_ITEM_MENU "$dir/shell.log"
grep -q UNITYQT_WALLPAPER_MENU "$dir/shell.log"
! grep -q UNITYQT_DESKTOP_POSITION_SAVE_FAILED "$dir/shell.log"
(( failed == 0 ))
echo "Physical operator checks PASS; disposable items may be moved to Trash manually." | tee "$dir/result.txt"
