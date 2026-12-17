#!/usr/bin/env bash
# Physical check of the persistent global menu and application-name panel
# layout (docs/persistent-global-menu.md). Run inside a UnityQt login after
# `bash update-standalone.sh` at this revision. No input is injected and
# nothing is installed or restarted. Evidence: host offscreen fixture at five
# scales, three delayed full-screen captures (when Spectacle is present),
# native font/scale settings and operator answers.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
root=/usr/local/share/unityqt-standalone
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]] || { echo "Run inside the UnityQt session." >&2; exit 1; }
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-panel-menu-XXXXXXXX")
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
prior=$(ls -t "$HOME"/unityplasma-standalone-live-update-*.zip 2>/dev/null | head -n 1 || :)
[[ -n "$prior" ]] && cp "$prior" "$dir/prior-${prior##*/}"
{
    echo "source $(git rev-parse HEAD)"; git status --porcelain --untracked-files=no
    echo "installed $(cat "$root/revision" 2>&1)"
    dpkg-query -W qt6-base-dev qml6-module-org-kde-kirigami kwin-wayland 2>&1 || :
    echo "== fonts"; kreadconfig6 --group General --key font 2>&1 || :
    echo "== outputs"; kscreen-doctor -o 2>&1 | sed 's/\x1b\[[0-9;]*m//g' || :
} > "$dir/environment.txt"
if [[ $(cat "$root/revision" 2>/dev/null) != "$(git rev-parse HEAD)" ]]; then
    echo "Installed shell is not this revision; run bash update-standalone.sh first. See environment.txt." | tee "$dir/result.txt"
    exit 1
fi
# Offscreen fixture on the host Qt (evidence level: fixture).
cmake -S . -B build/standalone -DUNITY_STANDALONE_TEST=ON > "$dir/fixture-configure.log" 2>&1
cmake --build build/standalone --target panel-menu-layout-test panel-drag-test -j2 > "$dir/fixture-build.log" 2>&1
mkdir -p sandbox
stage=$(mktemp -d "$PWD/sandbox/panel-menu-fixture-XXXXXXXX")
# Same staging as the shell: generated panel strips and the pinned original
# window artwork, so the fixture renders and loads the real controls.
python3 tools/stage-panel.py "$stage/panel" > "$dir/fixture-stage.log" 2>&1
python3 tools/stage-window-art.py "$stage/panel" "$stage/window-art" >> "$dir/fixture-stage.log" 2>&1
fixture=$stage/panel/contents/ui
cp standalone/StandalonePanel.qml "$fixture/"
fixture_rc=0
for scale in 1 1.25 1.5 1.75 2; do
    env QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=$scale build/standalone/panel-menu-layout-test "$fixture" "$dir/fixture-$scale" \
        > "$dir/fixture-layout-$scale.log" 2>&1 || fixture_rc=1
    env QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=$scale build/standalone/panel-drag-test "$fixture" \
        > "$dir/fixture-drag-$scale.log" 2>&1 || fixture_rc=1
done
grep -H '^RESULT' "$dir"/fixture-*.log | sed "s|$dir/||" | tee "$dir/fixture-summary.txt"
rm -rf "$stage"
(( fixture_rc == 0 )) || { echo "Offscreen fixture failed; see fixture-*.log" | tee "$dir/result.txt"; exit 1; }
# Spectacle waits 4 s so the application window, not this terminal, is active;
# that also clears KWin's 600 ms popup fade if a menu was just closed.
capture() {
    local name=$1 text=$2
    printf '\n%s\n' "$text"
    read -r -p 'Press Enter, then click that window within 4 seconds (do not open a menu): ' _
    if command -v spectacle >/dev/null; then
        spectacle -b -n -f -d 4000 -o "$dir/screen-$name.png" > "$dir/spectacle-$name.log" 2>&1 \
            || echo "capture failed" >> "$dir/spectacle-$name.log"
    else
        echo "spectacle not installed; no capture" > "$dir/spectacle-$name.log"
    fi
    sleep 1
}
capture restored "1/3 Open an application that has a global menu (for example Dolphin or Kate) in a normal, NOT maximized window."
capture maximized "2/3 Maximize that same window."
capture nomenu "3/3 Open an application without a global menu (for example Firefox), NOT maximized."
ask() { local a; read -r -p "$1 [yes / describe the problem]: " a; printf '%s' "$a"; }
echo
echo "Now use the panel freely: switch windows, maximize/restore, open menus by mouse and keyboard."
answers=(
  "restored|Restored window: application name (not document title) shown, with its menu items directly to its right, without hovering?"
  "maximized|Maximized window: window buttons in place of the name, menu items in their usual place, without hovering?"
  "controls|Do the window buttons still look and work as before (close, minimize, restore)?"
  "nomenu|Application without a menu: just its name (restored) or just the window buttons (maximized)?"
  "focus|Switching between applications updates the name and menu position correctly?"
  "interaction|Menus open on click, submenus and keyboard navigation (arrows, Enter, Escape) work as before?"
  "fonts|Fonts, colours and spacing of the name and menu items look unchanged?"
  "drag|Dragging a maximized window down from empty panel space still restores and moves it?"
)
args=()
for entry in "${answers[@]}"; do
    args+=("${entry%%|*}" "$(ask "${entry#*|}")")
done
python3 - "$dir/operator.json" "${args[@]}" <<'PY'
import json,sys
v=sys.argv[2:]
json.dump(dict(zip(v[0::2],v[1::2])),open(sys.argv[1],"w"),indent=2)
PY
# Prompts accept free text such as "yes perfect": the first word decides.
if python3 - "$dir/operator.json" <<'PY'
import json,sys
a=json.load(open(sys.argv[1]))
bad=[k for k,v in a.items() if (v.strip().split() or [""])[0].lower().strip(".,!") not in ("yes","y")]
print("operator problems:",", ".join(bad) if bad else "none")
sys.exit(1 if bad else 0)
PY
then echo "PASS fixture and operator answers" | tee "$dir/result.txt"
else echo "FAIL operator reported a problem; see operator.json" | tee "$dir/result.txt"; exit 1
fi
