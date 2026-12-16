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
# Every check names its own unique disposable fixture and records the exact
# file/payload result, rather than inferring a runtime failure from a yes/no.
sample=$(mktemp "$desktop/UQ-copy-XXXXXX.txt")
marker="UnityQt qualification ${sample##*/}"
printf '%s\n' "$marker" > "$sample"
ask() {
    local answer
    read -r -p "$2 [yes / describe problems]: " answer
    printf '%s: %s\n' "$1" "$answer" | tee -a "$dir/operator.txt"
    [[ "$answer" == yes ]] || failed=1
}
failed=0
check_copies() {
    python3 - "$sample" "$marker" <<'PYTEST'
import pathlib,sys
p=pathlib.Path(sys.argv[1]); expected=(sys.argv[2]+"\n").encode()
owned=[f for f in p.parent.glob(p.stem+"*") if f.is_file() and not f.is_symlink()]
matches=[f for f in owned if f.stat().st_size==len(expected) and f.read_bytes()==expected]
for f in sorted(owned): print(f.name, f in matches)
print("matching copies:", len(matches)-int(p in matches))
sys.exit(not (p in matches and len(matches)==3))
PYTEST
}
echo "COPY: select the exact new desktop file ${sample##*/}. Ctrl+C, Ctrl+V twice. Do not Undo yet."
ask copies 'Did both copies complete without unnecessary dialogs?'
if ! check_copies > "$dir/duplicate-files.txt"; then
    cat "$dir/duplicate-files.txt"
    echo "The named fixture did not match. Please verify the exact file above and create only the missing copies."
    read -r -p 'Press Enter when done (or leave unchanged to record the discrepancy): '
    check_copies > "$dir/duplicate-files-recheck.txt" || failed=1
fi
echo "Now select ORIGINAL ${sample##*/}, Ctrl+D, then Ctrl+Z."
ask undo 'Did Duplicate and Undo work?'
renameSample=$(mktemp "$desktop/UQ-name-XXXXXX.txt")
printf 'UnityQt rename fixture %s\n' "${renameSample##*/}" > "$renameSample"
renamed="${renameSample%.txt}-renamed.txt"
echo "RENAME: click ${renameSample##*/} once to select; wait a second."
echo "Click its filename once, wait for the inline editor, type ${renamed##*/} (select all first), then Enter."
ask rename 'Did the delayed filename click show the inline editor and rename the file?'
for _ in {1..30}; do [[ -f "$renamed" && ! -e "$renameSample" ]] && break; sleep 0.2; done
if [[ -f "$renamed" && ! -e "$renameSample" ]]; then
    echo "PASS: named fixture renamed" | tee "$dir/rename.txt"
else echo "FAIL: named fixture not renamed" | tee "$dir/rename.txt"; failed=1; fi
echo "Try rapid double-click to open (if double-click activation is configured), selection, Ctrl+click, and dragging the named test icons."
ask rename-gestures 'Did opening, selection and dragging remain normal without unintended rename?'
echo "BOUNDS: drag the named test icons near the bottom and right edges; verify complete icons/labels remain inside."
echo "Temporarily choose larger icon size, then restore it; verify positions remain in bounds. If paging appears, try Next/Previous or wheel."
ask geometry 'Are icons fully inside the usable desktop and any overflow reachable?'
trashSample=$(mktemp "$desktop/UQ-bin-XXXXXX.txt")
trashMarker="UnityQt Trash qualification ${trashSample##*/}"
printf '%s\n' "$trashMarker" > "$trashSample"
check_trash() {
    python3 - "$trashSample" "$trashMarker" <<'PYTEST'
import os,pathlib,sys,urllib.parse
p=pathlib.Path(sys.argv[1]); expected=(sys.argv[2]+"\n").encode()
if p.exists():
    print("Named fixture still exists:",p.name); sys.exit(1)
# Freedesktop Trash can be in the user's data folder or the source mount.
parent=p.parent.resolve(); source=parent/p.name; mount=parent
while mount.parent!=mount and mount.parent.stat().st_dev==parent.stat().st_dev: mount=mount.parent
uid=os.getuid()
roots=[(pathlib.Path(os.environ.get("XDG_DATA_HOME",str(pathlib.Path.home()/".local/share")))/"Trash",None),
       (mount/(".Trash-"+str(uid)),mount),(mount/".Trash"/str(uid),mount)]
for root,base in roots:
    for info in (root/"info").glob(p.stem+"*.trashinfo"):
        try:
            line=next(l for l in info.read_text().splitlines() if l.startswith("Path="))
            path=pathlib.Path(urllib.parse.unquote(line[5:]))
            if not path.is_absolute() and base is not None: path=base/path
            if path!=source and path!=p: continue
            item=root/"files"/info.name.removesuffix(".trashinfo")
            if item.is_file() and not item.is_symlink() and item.stat().st_size==len(expected) and item.read_bytes()==expected:
                print("PASS: exact named fixture and payload in Trash");sys.exit(0)
        except (OSError,StopIteration,UnicodeError): continue
print("Named fixture left Desktop, but matching Trash metadata/payload not found");sys.exit(1)
PYTEST
}
echo "TRASH: drag ONLY the exact new desktop file ${trashSample##*/} onto the launcher Trash and confirm."
ask launcher-trash 'Did the named fixture move to Trash?'
for _ in {1..30}; do [[ -e "$trashSample" ]] || break; sleep 0.2; done
if ! check_trash > "$dir/launcher-trash.txt"; then
    cat "$dir/launcher-trash.txt"
    if [[ -e "$trashSample" ]]; then
        echo "The named file is still on Desktop. Retry using exactly ${trashSample##*/}."
        read -r -p 'Press Enter when done (or leave unchanged to record the discrepancy): '
        for _ in {1..30}; do [[ -e "$trashSample" ]] || break; sleep 0.2; done
    fi
    check_trash > "$dir/launcher-trash-recheck.txt" || failed=1
fi
ask polish 'Are the accepted desktop appearance and interactions still intact?'
journalctl --user --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$inv" |
    grep -E 'UNITYQT_(DESKTOP_FILES_READY|DESKTOP_ITEM_MENU|WALLPAPER_MENU|DESKTOP_POSITION_SAVE_FAILED|RELEASE_READY)' > "$dir/shell.log" || :
[[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]
grep -q UNITYQT_DESKTOP_FILES_READY "$dir/shell.log"
! grep -q UNITYQT_DESKTOP_POSITION_SAVE_FAILED "$dir/shell.log"
(( failed == 0 ))
echo "Physical operator checks PASS; disposable items may be moved to Trash manually." | tee "$dir/result.txt"
