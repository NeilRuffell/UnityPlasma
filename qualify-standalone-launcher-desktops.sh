#!/usr/bin/env bash
# Physical qualification of launcher virtual-desktop isolation.
# Run inside a UnityQt login after update-standalone.sh. Shell-only change: no
# login maintenance or re-login. Uses five plain fixture windows of its own
# (captions "UnityQt LDT ..."), moves only those between desktops with KWin
# scripting, switches desktops through KWin's D-Bus manager and asks the
# operator for native touchpad swipes. No input is injected. Needs at least two
# virtual desktops; returns to the desktop that was current at the start.
# Evidence: shell journal UNITYQT_LAUNCHER_DESKTOP lines (the launcher's own
# indicator state), KWin's desktop/window state, host offscreen fixture,
# operator answers.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]] || { echo "Run inside the UnityQt session." >&2; exit 1; }
mkdir -p evidence sandbox
dir=$(mktemp -d "$PWD/evidence/standalone-launcher-desktops-XXXXXXXX")
run=$dir/run; mkdir -p "$run"
archive="$HOME/unityplasma-${dir##*/}.zip"
fixtures=()
original=""
finish() {
    rc=$?
    trap - EXIT
    touch "$run/fixture-stop"; sleep 1
    for p in "${fixtures[@]}"; do kill "$p" 2>/dev/null || :; done
    if [[ -n "$original" ]]; then
        gdbus call --session --dest org.kde.KWin --object-path /VirtualDesktopManager \
            --method org.freedesktop.DBus.Properties.Set org.kde.KWin.VirtualDesktopManager current "<'$original'>" > /dev/null 2>&1 || :
    fi
    printf '%s\n' "$rc" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib,sys,zipfile
root=pathlib.Path(sys.argv[1])
with zipfile.ZipFile(sys.argv[2],"x",compression=zipfile.ZIP_DEFLATED) as z:
    for p in sorted(root.rglob("*")):
        if p.is_file(): z.write(p,p.relative_to(root))
PY
    echo "Evidence: $archive"
    exit "$rc"
}
trap finish EXIT
prior=$(ls -t "$HOME"/unityplasma-standalone-live-update-*.zip 2>/dev/null | head -n 1 || :)
[[ -n "$prior" ]] && cp "$prior" "$dir/prior-${prior##*/}"
root=/usr/local/share/unityqt-standalone
{
    git rev-parse HEAD; git status --porcelain --untracked-files=no
    cat "$root/revision" 2>&1 || :
    dpkg-query -W kwin-wayland plasma-wayland-protocols qt6-base-dev 2>&1 || :
} > "$dir/environment.txt"
# The installed shell must be this revision (update-standalone.sh first).
if [[ $(cat "$root/revision" 2>/dev/null) != "$(git rev-parse HEAD)" ]]; then
    echo "Installed shell is not this revision; run update-standalone.sh first. See environment.txt." | tee "$dir/result.txt"
    exit 1
fi
# Host offscreen fixture (evidence level: fixture, not compositor).
cmake -S . -B build/standalone -DUNITY_STANDALONE_TEST=ON > "$dir/fixture-configure.log" 2>&1
cmake --build build/standalone --target launcher-desktop-test unityqt-desktop-fixture -j2 > "$dir/fixture-build.log" 2>&1
fixture=$(mktemp -d "$PWD/sandbox/launcher-desktop-fixture-XXXXXXXX")
mkdir -p "$fixture/generated"
cp containments/launcher/contents/ui/LauncherSurface.qml standalone/StandaloneLauncher.qml standalone/LauncherMediaPlayers.qml "$fixture/"
echo 'var files = {};' > "$fixture/generated/assets.js"
printf '{"screens":[{"name":"eDP-1","x":0,"y":0,"width":1366,"height":768,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1}]}\n' > "$fixture/screens.json"
fixture_rc=0
for scale in 1 1.25 1.5 1.75 2; do
    env QT_QPA_PLATFORM="offscreen:configfile=$fixture/screens.json" QT_SCALE_FACTOR=$scale \
        build/standalone/launcher-desktop-test "$fixture" > "$dir/fixture-$scale.log" 2>&1 || fixture_rc=1
done
grep -h '^RESULT' "$dir"/fixture-*.log | tee "$dir/fixture-summary.txt"
rm -rf "$fixture"
(( fixture_rc == 0 )) || { echo "Offscreen fixture failed; see fixture-*.log" | tee "$dir/result.txt"; exit 1; }

inv=$(systemctl --user show "$unit" -p InvocationID --value)
python3 tools/live-desktop-fixture.py state "$run/state-initial.json"
read -r original count < <(python3 -c 'import json,sys;d=json.load(open(sys.argv[1]));print(d["current"],len(d["desktops"]))' "$run/state-initial.json")
if (( count < 2 )); then
    original=""
    echo "Needs at least two virtual desktops. Add one with the launcher's workspace button (Add Workspace), then rerun." | tee "$dir/result.txt"
    exit 1
fi
desk_id() { python3 -c 'import json,sys;print(json.load(open(sys.argv[1]))["desktops"][int(sys.argv[2])])' "$run/state-initial.json" "$1"; }
switch() { gdbus call --session --dest org.kde.KWin --object-path /VirtualDesktopManager \
    --method org.freedesktop.DBus.Properties.Set org.kde.KWin.VirtualDesktopManager current "<'$(desk_id "$1")'>" > /dev/null; }
place() { python3 tools/live-desktop-fixture.py place "UnityQt LDT $1" "$2" >> "$run/placements.jsonl"; }
steps=$run/steps.txt; : > "$steps"
step() { echo "$1 $(date +%Y-%m-%dT%H:%M:%S.%3N) $2" >> "$steps"; }
settle() { sleep 1.5; }
switch 0; settle
for f in "A1 org.unityqt.alpha" "A2 org.unityqt.alpha" "B1 org.unityqt.bravo" "C1 org.unityqt.charlie" "D1 org.unityqt.delta"; do
    set -- $f
    build/standalone/unityqt-desktop-fixture "$2" "UnityQt LDT $1" "$run/fixture-stop" 900 > "$run/fixture-$1.log" 2>&1 &
    fixtures+=($!)
    for ((i=0;i<40;i++)); do grep -q UNITYQT_DESKTOP_FIXTURE_SHOWN "$run/fixture-$1.log" && break; sleep .25; done
done
settle
step baseline "0:alpha=2,bravo=1,charlie=1,delta=1"; settle
step distributed "0:alpha=1,charlie=1,delta=1"
place A2 1; place B1 1; place C1 0,1; place D1 all; settle
step dbus-switch "1:alpha=1,bravo=1,charlie=1,delta=1"
switch 1; settle
step dbus-back "0:alpha=1,charlie=1,delta=1"
switch 0; settle
cat <<'EOF'

Five small "UnityQt LDT" test windows are open. On workspace 1 the launcher
should show running markers for three test applications; workspace 2 has four.
Optionally open one of your own pinned applications on workspace 1 only.

 1. Use your native touchpad swipe to move to workspace 2 (the launcher's
    workspace button reads 2). Watch the launcher's running markers.
EOF
step gesture-next "1:alpha=1,bravo=1,charlie=1,delta=1"
read -r -p 'Press Enter when you are on workspace 2: ' _
cat <<'EOF'
 2. Swipe back to workspace 1 (the workspace button reads 1).
EOF
step gesture-back "0:alpha=1,charlie=1,delta=1"
read -r -p 'Press Enter when you are back on workspace 1: ' _
settle
step move-arrives "0:alpha=1,bravo=1,charlie=1,delta=1"
place B1 0; settle
step move-leaves "0:bravo=1,charlie=1,delta=1"
place A1 1; settle
step all-off "0:bravo=1,charlie=1,delta=1"
python3 tools/live-desktop-fixture.py alloff "UnityQt LDT D1" >> "$run/placements.jsonl"; settle
step all-off-elsewhere "1:alpha=2,charlie=1"
switch 1; settle
step final "0:bravo=1,charlie=1,delta=1"
switch 0; settle
step end ""
python3 tools/live-desktop-fixture.py state "$run/state-final.json"
touch "$run/fixture-stop"
ask() { local a; read -r -p "$1 [yes / describe the problem]: " a; printf '%s' "$a"; }
immediate=$(ask 'During both swipes, did the launcher markers change at once to match the workspace shown?')
pins=$(ask 'Did your pinned launcher icons stay present and in the same order on both workspaces?')
interactions=$(ask 'Do launcher clicks, right-click menus, pin dragging and appearance look and work as before?')
python3 - "$dir/operator.json" "$immediate" "$pins" "$interactions" <<'PY'
import json,sys
json.dump(dict(zip(("immediate","pins-preserved","interactions"),sys.argv[2:])),open(sys.argv[1],"w"),indent=2)
PY
# Shell journal for this invocation, with wall-clock milliseconds as in the steps.
journalctl --user --no-pager -o json "_SYSTEMD_INVOCATION_ID=$inv" | python3 -c '
import datetime,json,sys
for line in sys.stdin:
    e=json.loads(line); m=e.get("MESSAGE")
    if not isinstance(m,str) or "UNITYQT_" not in m: continue
    if not any(k in m for k in ("UNITYQT_LAUNCHER_DESKTOP","UNITYQT_DESKTOP_","UNITYQT_RELEASE_READY","UNITYQT_WINDOW_PROTOCOL")): continue
    t=datetime.datetime.fromtimestamp(int(e["__REALTIME_TIMESTAMP"])/1e6)
    print(t.strftime("%Y-%m-%dT%H:%M:%S.")+"%03d"%(t.microsecond//1000),m)
' > "$run/shell.log"
if [[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]; then echo alive > "$run/shell-alive.txt"; else echo restarted > "$run/shell-alive.txt"; fi
python3 tools/check-launcher-desktops.py --physical "$dir" | tee "$dir/result.txt"
