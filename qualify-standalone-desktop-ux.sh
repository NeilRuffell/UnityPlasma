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
    [[ -z "${copy_baseline:-}" ]] || rm -f -- "$copy_baseline"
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
# Every check uses a unique disposable payload. The private baseline excludes
# pre-existing files; it is removed on exit and never included in evidence.
sample=$(mktemp "$desktop/UQ-copy-XXXXXX.txt")
marker="UnityQt qualification ${sample##*/}"
printf '%s\n' "$marker" > "$sample"
copy_baseline=$(mktemp)
python3 tools/check-desktop-copy.py "$sample" "$copy_baseline" "$marker" --snapshot
ask() {
    local answer
    read -r -p "$2 [yes / describe problems]: " answer
    printf '%s: %s\n' "$1" "$answer" | tee -a "$dir/operator.txt"
    [[ "$answer" == yes ]] || failed=1
}
failed=0
check_copies() {
    python3 tools/check-desktop-copy.py "$sample" "$copy_baseline" "$marker"
}
echo "COPY: select exactly ${sample##*/}, Ctrl+C, Ctrl+V once."
echo "Wait for the first copy to appear; Ctrl+V once more; wait for the second copy. Do not Undo yet."
ask copies 'Did both copies complete without unnecessary dialogs?'
if ! check_copies > "$dir/duplicate-files.txt"; then
    cat "$dir/duplicate-files.txt"
    echo "Automated observation is not a PASS; review the result alongside the operator answer."
    failed=1
fi
# Trash, bounds, position persistence and native interaction were already
# physically accepted. This focused script records copy and editor evidence.
renameSample=$(mktemp "$desktop/UQ-name-XXXXXX-long-filename.txt")
printf 'UnityQt rename fixture %s\n' "${renameSample##*/}" > "$renameSample"
renamed="${renameSample%.txt}-renamed.txt"
cat <<CHECK
RENAME EDITOR: select exactly ${renameSample##*/}, wait a second, then click the filename.
Compare with Dolphin: centered wrapped text, thin rectangular native frame,
native text selection, no orange (or theme-colored) icon-cell background,
and the full editor stays within its cell.
Press Escape and confirm original label returns. Reopen the editor, select
all, enter ${renamed##*/}, then Enter. Double-click the renamed file to open
normally (with double-click activation configured). Close its app if desired.
CHECK
ask editor-appearance 'Does the inline editor now look and wrap like the Dolphin reference?'
ask rename-gestures 'Did delayed click, Escape, Enter and normal opening all work?'
for _ in {1..30}; do [[ -f "$renamed" && ! -e "$renameSample" ]] && break; sleep 0.2; done
if [[ -f "$renamed" && ! -e "$renameSample" ]]; then
    echo "PASS: exact named fixture renamed" | tee "$dir/rename.txt"
else echo "FAIL: named fixture not renamed" | tee "$dir/rename.txt"; failed=1; fi
journalctl --user --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$inv" |
    grep -E 'UNITYQT_(DESKTOP_FILES_READY|DESKTOP_ITEM_MENU|WALLPAPER_MENU|DESKTOP_POSITION_SAVE_FAILED|RELEASE_READY)' > "$dir/shell.log" || :
[[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]
grep -q UNITYQT_DESKTOP_FILES_READY "$dir/shell.log"
! grep -q UNITYQT_DESKTOP_POSITION_SAVE_FAILED "$dir/shell.log"
(( failed == 0 ))
echo "Physical operator checks PASS; disposable items may be moved to Trash manually." | tee "$dir/result.txt"
