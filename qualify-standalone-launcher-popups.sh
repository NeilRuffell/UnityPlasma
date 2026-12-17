#!/usr/bin/env bash
# Physical qualification of the Unity launcher tooltips and quicklists, and of
# the removal of panel indicator/tray hover tooltips.
# Run inside a UnityQt login after update-standalone.sh. Shell-only change: no
# login maintenance or re-login. No input is injected: the operator hovers,
# clicks and types while the script waits for the shell's own journal markers,
# then reads popup and window geometry from KWin (read-only scripting).
# Opens two plain fixture windows of its own ("UnityQt LQP A1/A2") and a
# libunity-style LauncherEntry exporter that adds three test rows to the first
# pinned application's quicklist; nothing else is launched by the script.
# Evidence: host offscreen fixture at 1-2 scale, shell journal markers, KWin
# geometry dumps, exporter log, operator answers; one ZIP in $HOME.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]] || { echo "Run inside the UnityQt session." >&2; exit 1; }
mkdir -p evidence sandbox
dir=$(mktemp -d "$PWD/evidence/standalone-launcher-popups-XXXXXXXX")
run=$dir/run; mkdir -p "$run"
archive="$HOME/unityplasma-${dir##*/}.zip"
pids=()
finish() {
    rc=$?
    trap - EXIT
    touch "$run/fixture-stop"; sleep 1
    for p in "${pids[@]}"; do kill "$p" 2>/dev/null || :; done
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
root=/usr/local/share/unityqt-standalone
{
    git rev-parse HEAD; git status --porcelain --untracked-files=no
    cat "$root/revision" 2>&1 || :
    dpkg-query -W kwin-wayland qt6-base-dev qt6-wayland liblayershellqtinterface6 2>&1 || :
} > "$dir/environment.txt"
if [[ $(cat "$root/revision" 2>/dev/null) != "$(git rev-parse HEAD)" ]]; then
    echo "Installed shell is not this revision; run update-standalone.sh first. See environment.txt." | tee "$dir/result.txt"
    exit 1
fi

# 1. Host offscreen fixture (evidence level: fixture, not compositor), on a
#    private session bus with fresh XDG paths; its only launch is the fixture
#    desktop action writing a marker file inside the sandbox.
cmake -S . -B build/standalone -DUNITY_STANDALONE_TEST=ON > "$dir/fixture-configure.log" 2>&1
cmake --build build/standalone --target launcher-popups-test unityqt-launcher-entry-fixture unityqt-desktop-fixture -j2 \
    > "$dir/fixture-build.log" 2>&1
fixture=$(mktemp -d "$PWD/sandbox/launcher-popups-fixture-XXXXXXXX")
mkdir -p "$fixture/ui/generated"
cp containments/launcher/contents/ui/LauncherSurface.qml standalone/StandaloneLauncher.qml standalone/LauncherMediaPlayers.qml "$fixture/ui/"
echo 'var files = {};' > "$fixture/ui/generated/assets.js"
printf '{"screens":[{"name":"eDP-1","x":0,"y":0,"width":1366,"height":768,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1}]}\n' > "$fixture/screens.json"
fixture_rc=0
for scale in 1 1.25 1.5 1.75 2; do
    d=$fixture/run-$scale; mkdir -p "$d/config" "$d/data/applications" "$d/cache" "$d/rt"; chmod 700 "$d/rt"
    sed "s|@MARKER@|$d/action-marker|g" tests/fixtures/org.unityqt.popupfixture.desktop.in > "$d/data/applications/org.unityqt.popupfixture.desktop"
    env -u DBUS_SESSION_BUS_ADDRESS -u WAYLAND_DISPLAY -u DISPLAY XDG_CONFIG_HOME="$d/config" XDG_DATA_HOME="$d/data" \
        XDG_CACHE_HOME="$d/cache" XDG_RUNTIME_DIR="$d/rt" QT_QPA_PLATFORM="offscreen:configfile=$fixture/screens.json" \
        QT_SCALE_FACTOR=$scale QT_QUICK_BACKEND=software \
        timeout 180 dbus-run-session -- build/standalone/launcher-popups-test "$fixture/ui" "$dir/fixture-$scale" \
        org.unityqt.popupfixture.desktop "$d/action-marker" > "$dir/fixture-$scale.log" 2>&1 || fixture_rc=1
done
grep -h '^RESULT' "$dir"/fixture-*.log | tee "$dir/fixture-summary.txt"
rm -rf "$fixture"
(( fixture_rc == 0 )) || { echo "Offscreen fixture failed; see fixture-*.log" | tee "$dir/result.txt"; exit 1; }

# 2. Live session.
inv=$(systemctl --user show "$unit" -p InvocationID --value)
journal() { journalctl --user --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$inv"; }
count() { journal | grep -c -- "$1" || :; }
# Waits for one more journal line containing $1 (and $2 when given).
wait_marker() {
    local tag=$1 filter=${2:-} before after i
    before=$(journal | grep -- "$tag" | grep -c -- "$filter" || :)
    for ((i=0;i<600;i++)); do
        after=$(journal | grep -- "$tag" | grep -c -- "$filter" || :)
        (( after > before )) && return 0
        sleep .2
    done
    echo "  (timed out waiting; continuing)"; return 1
}
# KWin sample after DELAY seconds. steps.txt records when the sample began and
# ended, for reconciliation with the shell journal. Closed popups stay in KWin's
# stacking order as deleted windows during the 600 ms "Fading popups" effect;
# the dump records KWin's deleted flag and samples taken after a popup change
# wait longer than that.
dump() {
    local start
    sleep "${2:-.6}"
    start=$(date +%Y-%m-%dT%H:%M:%S.%3N)
    python3 tools/live-desktop-fixture.py popups "$run/kwin-$1.json" || echo "dump $1 failed" >> "$run/errors.txt"
    echo "$1 $start $(date +%Y-%m-%dT%H:%M:%S.%3N)" >> "$run/steps.txt"
}
for n in A1 A2; do
    build/standalone/unityqt-desktop-fixture org.unityqt.alpha "UnityQt LQP $n" "$run/fixture-stop" 1200 > "$run/fixture-$n.log" 2>&1 &
    pids+=($!)
    for ((i=0;i<40;i++)); do grep -q UNITYQT_DESKTOP_FIXTURE_SHOWN "$run/fixture-$n.log" && break; sleep .25; done
done
pinned=$(journal | grep UNITYQT_LAUNCHER_PINS | tail -n 1 | grep -o '"[^"]*\.desktop"' | head -n 1 | tr -d '"' || :)
if [[ -n "$pinned" ]]; then
    build/standalone/unityqt-launcher-entry-fixture "$pinned" "$run/fixture-stop" > "$run/exporter.log" 2>&1 &
    pids+=($!)
    sleep 1
fi
echo "$pinned" > "$run/exporter-target.txt"
pinned_name=${pinned%.desktop}; pinned_name=${pinned_name##*.}
dump initial 0
cat <<EOF

Two small "UnityQt LQP" test windows are open; the launcher shows one running
test icon for them (a generic icon near the bottom of the launcher).
Follow each step; the script continues by itself when the shell reports it.

 1. Rest the pointer on the test icon for about a second until its tooltip appears.
EOF
wait_marker UNITYQT_LAUNCHER_TOOLTIP org.unityqt.alpha && dump tooltip-alpha
echo " 2. Move the pointer straight to your first pinned icon ($pinned_name). Its tooltip should replace the first at once."
wait_marker UNITYQT_LAUNCHER_TOOLTIP "${pinned%.desktop}" && dump tooltip-second 1
echo " 3. Move the pointer off the launcher onto the desktop and leave it there."
read -r -p '    Press Enter here once the pointer rests on the desktop: ' _
dump tooltip-gone 1
echo " 4. Right-click the test icon. Do not click anything yet."
wait_marker UNITYQT_QUICKLIST_OPEN org.unityqt.alpha && dump quicklist-alpha
echo " 5. Press Down, Down, Enter on the keyboard (selects the first test window)."
wait_marker UNITYQT_QUICKLIST_ACTIVATE "window:" && dump window-activated 1
echo " 6. Right-click the test icon again, then press Escape."
wait_marker UNITYQT_QUICKLIST_DISMISSED
echo " 7. Right-click the test icon again, then click an empty area of the desktop."
wait_marker UNITYQT_QUICKLIST_OPEN org.unityqt.alpha; wait_marker UNITYQT_QUICKLIST_DISMISSED
if [[ -n "$pinned" ]]; then
    echo " 8. Right-click your first pinned icon ($pinned_name). Click \"UnityQt Test Toggle\"."
    wait_marker UNITYQT_QUICKLIST_OPEN "${pinned%.desktop}" && dump quicklist-pinned
    wait_marker UNITYQT_QUICKLIST_ACTIVATE "${pinned%.desktop}"
    echo " 9. Right-click it again: the toggle now has a tick. Click \"UnityQt Test Action\"."
    wait_marker UNITYQT_QUICKLIST_OPEN "${pinned%.desktop}"; wait_marker UNITYQT_QUICKLIST_ACTIVATE "${pinned%.desktop}"
fi
echo "10. Left-click the test icon: the window spread shows both test windows. Pick either one."
read -r -p '    Press Enter here when done: ' _
cat <<'EOF'
11. Optional: right-click a pinned application that offers its own actions
    (for example Firefox "New Window" or Konsole "New Tab"), and click one.
EOF
read -r -p '    Press Enter here when done, or to skip: ' _
cat <<'EOF'
12. Optional: open an application that is not pinned, right-click its icon,
    choose "Lock to Launcher", then right-click again and "Unlock from Launcher".
EOF
read -r -p '    Press Enter here when done, or to skip: ' _
echo "13. Right-click the test icon and choose Quit (both test windows close)."
wait_marker UNITYQT_QUICKLIST_ACTIVATE "quit" && dump after-quit 1.5
cat <<'EOF'
14. Rest the pointer for two seconds on each top-panel indicator and on a
    tray icon. No hover tooltips should appear (menus still open on click).
EOF
read -r -p '    Press Enter here when done: ' _
touch "$run/fixture-stop"
ask() { local a; read -r -p "$1 [yes / describe the problem]: " a; printf '%s' "$a"; }
appearance=$(ask 'Did tooltips and quicklists look like Unity 7 (dark translucent body, arrow on the icon, glow, bold name, thin separators, white highlight)?')
placement=$(ask 'Were all popups fully visible, beside the icon you used, never clipped or at the launcher bottom?')
hover=$(ask 'Did tooltips stay steady (no flicker), appear after a short delay, switch at once between icons and hide when leaving?')
interaction=$(ask 'Did keyboard selection, Escape, clicking outside and the test rows (tick toggled) behave correctly?')
indicators=$(ask 'Were indicator and tray hover tooltips gone while their menus still work?')
preserved=$(ask 'Do launcher scrolling, pin dragging and the window spread still work as before?')
optional=$(ask 'Steps 11 and 12: did they work? (yes / skipped / describe)')
monitors=$(ask 'If you have more than one monitor or a fractional scale: did popups on each launcher behave the same? (yes / not applicable / describe)')
python3 - "$dir/operator.json" "$appearance" "$placement" "$hover" "$interaction" "$indicators" "$preserved" "$optional" "$monitors" <<'PY'
import json,sys
keys=("appearance","placement","hover","interaction","indicators","preserved","optional","monitors")
json.dump(dict(zip(keys,sys.argv[2:])),open(sys.argv[1],"w"),indent=2)
PY
journalctl --user --no-pager -o json "_SYSTEMD_INVOCATION_ID=$inv" | python3 -c '
import datetime,json,sys
keep=("UNITYQT_LAUNCHER_TOOLTIP","UNITYQT_QUICKLIST_","UNITYQT_LAUNCHER_ENTRY","UNITYQT_APPLICATION_ACTION","UNITYQT_LAUNCHER_PINS",
      "UNITYQT_RELEASE_READY","xdg_popup","positioner","qt.qpa.wayland","QQuickPopup")
for line in sys.stdin:
    e=json.loads(line); m=e.get("MESSAGE")
    if not isinstance(m,str) or not any(k in m for k in keep): continue
    t=datetime.datetime.fromtimestamp(int(e["__REALTIME_TIMESTAMP"])/1e6)
    print(t.strftime("%Y-%m-%dT%H:%M:%S.")+"%03d"%(t.microsecond//1000),m)
' > "$run/shell.log"
if [[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]; then echo alive > "$run/shell-alive.txt"; else echo restarted > "$run/shell-alive.txt"; fi
python3 tools/check-launcher-popups.py --physical "$dir" | tee "$dir/result.txt"
