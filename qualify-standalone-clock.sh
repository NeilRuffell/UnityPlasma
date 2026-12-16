#!/usr/bin/env bash
# Physical check of the panel clock and title typography (title: native
# family at Unity's Ubuntu Bold 11 size and weight) (Unity 7.4.5 indicator label:
# native family at Unity's 11 pt regular, floor-centred, 1 px #333 outline; see
# docs/clock-typography.md). Shares the panel fixture with the icon size
# check, which must keep passing. Run inside a UnityQt
# login after `bash update-standalone.sh` at this revision. No input is
# injected and nothing is installed or restarted. Evidence: host offscreen
# fixture at five scales, one full-screen capture (when Spectacle is present),
# native icon-theme/scale settings and operator answers.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
root=/usr/local/share/unityqt-standalone
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]] || { echo "Run inside the UnityQt session." >&2; exit 1; }
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-clock-XXXXXXXX")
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
    echo "== icon theme"; kreadconfig6 --group Icons --key Theme 2>&1 || :
    echo "== general font"; kreadconfig6 --group General --key font 2>&1 || :
    echo "== outputs"; kscreen-doctor -o 2>&1 | sed 's/\x1b\[[0-9;]*m//g' || :
} > "$dir/environment.txt"
if [[ $(cat "$root/revision" 2>/dev/null) != "$(git rev-parse HEAD)" ]]; then
    echo "Installed shell is not this revision; run bash update-standalone.sh first. See environment.txt." | tee "$dir/result.txt"
    exit 1
fi
# Offscreen fixture on the host Qt and Kirigami (evidence level: fixture).
cmake -S . -B build/standalone -DUNITY_STANDALONE_TEST=ON > "$dir/fixture-configure.log" 2>&1
cmake --build build/standalone --target panel-icon-test -j2 > "$dir/fixture-build.log" 2>&1
mkdir -p sandbox
fixture=$(mktemp -d "$PWD/sandbox/panel-clock-fixture-XXXXXXXX")
cp containments/panel/contents/ui/PanelSurface.qml containments/panel/contents/ui/WindowControls.qml \
   containments/panel/contents/ui/SessionControls.qml containments/panel/contents/ui/SessionBackend.qml \
   standalone/StandalonePanel.qml "$fixture/"
fixture_rc=0
for scale in 1 1.25 1.5 1.75 2; do
    env QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=$scale build/standalone/panel-icon-test "$fixture" "$dir/fixture-$scale.png" \
        > "$dir/fixture-$scale.log" 2>&1 || fixture_rc=1
done
grep -h '^RESULT' "$dir"/fixture-*.log | tee "$dir/fixture-summary.txt"
rm -rf "$fixture"
(( fixture_rc == 0 )) || { echo "Offscreen fixture failed; see fixture-*.log" | tee "$dir/result.txt"; exit 1; }
cat <<'EOF'
Look at the clock, the window title and the global menu (hover the panel with
an application such as Kate or Dolphin active). All use your system font
family at Unity's sizes: clock and menu 11 pt regular, title 11 pt bold
(slightly larger than before), each with a thin dark outline, centred.
EOF
read -r -p 'Press Enter to capture the screen (Spectacle, no window changes): ' _
if command -v spectacle >/dev/null; then
    spectacle -b -n -f -o "$dir/screen.png" > "$dir/spectacle.log" 2>&1 || echo "capture failed" >> "$dir/spectacle.log"
else
    echo "spectacle not installed; no capture" > "$dir/spectacle.log"
fi
ask() { local a; read -r -p "$1 [yes / describe the problem]: " a; printf '%s' "$a"; }
outline=$(ask 'Does the clock text have the same thin dark outline as the title, and look crisp?')
font=$(ask 'Does the clock size and regular weight now match Unity, in your system font family?')
centre=$(ask 'Is it vertically centred, with icons and spacing unchanged?')
controls=$(ask 'Does clicking the clock still open its calendar menu?')
title=$(ask 'Does the window title now match Unity (11 pt bold, your font family), not clipped?')
menu=$(ask 'Do the global menu entries match Unity (11 pt regular, outlined) and still open on click?')
python3 - "$dir/operator.json" "$outline" "$font" "$centre" "$controls" "$title" "$menu" <<'PY'
import json,sys
json.dump(dict(zip(("outline","font","vertical-centre","controls","title","menu"),sys.argv[2:])),open(sys.argv[1],"w"),indent=2)
PY
echo "PASS fixture; operator answers recorded" | tee "$dir/result.txt"
