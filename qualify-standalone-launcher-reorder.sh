#!/usr/bin/env bash
# Physical qualification of Unity 7-style animated launcher pin reordering.
# Run inside a UnityQt login from the candidate checkout. Shell-only change:
# no login maintenance or re-login.
#   1. If the installed shell is not this revision: measures the installed
#      (baseline) shell - idle CPU, and CPU during one operator drag - then runs
#      update-standalone.sh (guarded shell-only update; asks for sudo).
#   2. Host offscreen fixture at 1, 1.25, 1.5, 1.75 and 2 scale.
#   3. Candidate idle CPU, guided operator drags (the script waits for the
#      shell's own journal markers), animation-speed steps, idle CPU again.
# No input is injected and no setting is changed by the script; the operator
# changes the animation speed in System Settings and restores it. Drags are
# arranged so the pin order ends as it started.
# Evidence: one ZIP in $HOME, checked by tools/check-launcher-reorder.py.
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]] || { echo "Run inside the UnityQt session." >&2; exit 1; }
mkdir -p evidence sandbox
dir=$(mktemp -d "$PWD/evidence/standalone-launcher-reorder-XXXXXXXX")
run=$dir/run; mkdir -p "$run"
archive="$HOME/unityplasma-${dir##*/}.zip"
finish() {
    rc=$?
    trap - EXIT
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
    echo "installed $(cat "$root/revision" 2>&1 || :)"
    dpkg-query -W kwin-wayland qt6-base-dev qt6-wayland libkirigami6 qml6-module-org-kde-desktop 2>&1 || :
    echo "AnimationDurationFactor $(kreadconfig6 --group KDE --key AnimationDurationFactor 2>&1 || :)"
    kscreen-doctor -o 2>&1 | sed 's/\x1b\[[0-9;]*m//g' || :
} > "$dir/environment.txt"
[[ -z $(git status --porcelain --untracked-files=no) ]] || { echo "Checkout has local changes." | tee "$dir/result.txt"; exit 1; }

shell_pid() { "$root/start-session" --check-active; }
ticks() { awk '{print $14+$15}' "/proc/$1/stat"; }
hz=$(getconf CLK_TCK)
# CPU of the shell process over an interval, as % of one core.
measure_idle() { # LABEL SECONDS
    local pid t0 c0 t1 c1
    pid=$(shell_pid); t0=$(date +%s.%N); c0=$(ticks "$pid")
    sleep "$2"
    t1=$(date +%s.%N); c1=$(ticks "$pid")
    python3 -c "import json,sys;print(json.dumps({'label':'$1','pid':$pid,'seconds':$t1-$t0,'cpuPercent':100*($c1-$c0)/$hz/($t1-$t0)}))" >> "$run/cpu.jsonl"
}
cpu_begin() { cpu_pid=$(shell_pid); cpu_t0=$(date +%s.%N); cpu_c0=$(ticks "$cpu_pid"); }
cpu_end() { # LABEL
    local t1 c1; t1=$(date +%s.%N); c1=$(ticks "$cpu_pid")
    python3 -c "import json;print(json.dumps({'label':'$1','pid':$cpu_pid,'seconds':$t1-$cpu_t0,'cpuPercent':100*($c1-$cpu_c0)/$hz/($t1-$cpu_t0)}))" >> "$run/cpu.jsonl"
}
cat <<'EOF'

UnityQt launcher reordering qualification. Keep the pointer away from the
launcher unless a step asks for it. Answer questions with "yes" (or "yes ..."),
or describe the problem.
EOF

# 1. Baseline (installed shell), then the shell-only update.
if [[ $(cat "$root/revision" 2>/dev/null) != "$(git rev-parse HEAD)" ]]; then
    echo "baseline $(cat "$root/revision" 2>/dev/null)" > "$run/baseline-revision.txt"
    echo; echo "Baseline: measuring the installed launcher at rest for 20 s; do not touch anything."
    measure_idle baseline-idle 20
    echo "Baseline: drag your second pinned icon to the top of the launcher and drop it,"
    echo "then drag it back to the second place. Use the same calm pace you will use later."
    read -r -p '    Press Enter to start, then do the two drags: ' _
    cpu_begin
    read -r -p '    Press Enter when both drags are done: ' _
    cpu_end baseline-drags
    echo; echo "Installing this revision with the guarded shell-only update (asks for sudo)."
    before=$(ls -d evidence/standalone-live-update-* 2>/dev/null | sort || :)
    if ! bash update-standalone.sh > "$run/update.log" 2>&1; then
        echo "update-standalone.sh failed; see run/update.log" | tee "$dir/result.txt"; exit 1
    fi
    for u in $(ls -d evidence/standalone-live-update-* | sort); do
        grep -qxF "$u" <<<"$before" || cp -r "$u" "$run/update-evidence"
    done
    sleep 3
fi
[[ $(cat "$root/revision") == "$(git rev-parse HEAD)" ]] || { echo "Installed shell is not this revision." | tee "$dir/result.txt"; exit 1; }

# 2. Host offscreen fixture (evidence level: fixture, not compositor).
cmake -S . -B build/standalone -DUNITY_STANDALONE_TEST=ON > "$dir/fixture-configure.log" 2>&1
cmake --build build/standalone --target launcher-reorder-test -j2 > "$dir/fixture-build.log" 2>&1
fixture=$(mktemp -d "$PWD/sandbox/launcher-reorder-fixture-XXXXXXXX")
mkdir -p "$fixture/ui/generated"
cp containments/launcher/contents/ui/LauncherSurface.qml standalone/StandaloneLauncher.qml "$fixture/ui/"
echo 'var files = {};' > "$fixture/ui/generated/assets.js"
printf '{"screens":[{"name":"eDP-1","x":0,"y":0,"width":1366,"height":768,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1}]}\n' > "$fixture/screens.json"
fixture_rc=0
echo; echo "Running the offscreen fixture at five scales (about a minute)."
for scale in 1 1.25 1.5 1.75 2; do
    d=$fixture/run-$scale; mkdir -p "$d/config" "$d/data" "$d/cache" "$d/rt"; chmod 700 "$d/rt"
    env -u DBUS_SESSION_BUS_ADDRESS -u WAYLAND_DISPLAY -u DISPLAY XDG_CONFIG_HOME="$d/config" XDG_DATA_HOME="$d/data" \
        XDG_CACHE_HOME="$d/cache" XDG_RUNTIME_DIR="$d/rt" QT_QPA_PLATFORM="offscreen:configfile=$fixture/screens.json" \
        QT_SCALE_FACTOR=$scale QT_QUICK_BACKEND=software \
        timeout 180 build/standalone/launcher-reorder-test "$fixture/ui" > "$dir/fixture-$scale.log" 2>&1 || fixture_rc=1
done
grep -h '^RESULT' "$dir"/fixture-*.log | tee "$dir/fixture-summary.txt"
rm -rf "$fixture"
(( fixture_rc == 0 )) || { echo "Offscreen fixture failed; see fixture-*.log" | tee "$dir/result.txt"; exit 1; }

# 3. Live candidate.
inv=$(systemctl --user show "$unit" -p InvocationID --value)
journal() { journalctl --user --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$inv"; }
# Waits for one more journal line containing $1 and $2 (event filter).
wait_marker() {
    local tag=$1 filter=${2:-} before after i
    before=$(journal | grep -- "$tag" | grep -c -- "$filter" || :)
    for ((i=0;i<900;i++)); do
        after=$(journal | grep -- "$tag" | grep -c -- "$filter" || :)
        (( after > before )) && return 0
        sleep .2
    done
    echo "  (timed out waiting; continuing)"; echo "timeout $tag $filter $(date +%H:%M:%S)" >> "$run/timeouts.txt"; return 0
}
step() { echo "$1 $(date +%Y-%m-%dT%H:%M:%S.%3N)" >> "$run/steps.txt"; }
journal | grep UNITYQT_LAUNCHER_PINS | tail -n 1 > "$run/pins-initial.txt" || :
echo; echo "Candidate: measuring the launcher at rest for 20 s; do not touch anything."
measure_idle candidate-idle-before 20
cat <<'EOF'

 1. Drag your SECOND pinned icon slowly down past two icons, then back up,
    then change direction quickly a few times. Finally drop it at the very
    TOP of the pinned icons (first place).
    Watch: the icon follows the pointer; neighbours slide apart smoothly.
EOF
step drag-top; cpu_begin
wait_marker UNITYQT_LAUNCHER_DRAG '"event":"drop'; cpu_end candidate-drag-top
echo " 2. Drag that same icon (now first) back to the SECOND place and drop it."
step drag-back; cpu_begin
wait_marker UNITYQT_LAUNCHER_DRAG '"event":"drop'; cpu_end candidate-drag-back
cat <<'EOF'
 3. Drag your FIRST pinned icon to the very BOTTOM of the pinned icons (below
    the last pinned one, above any running applications) and drop it there.
EOF
step drag-last; wait_marker UNITYQT_LAUNCHER_DRAG '"event":"drop'
echo " 4. Drag that icon (now last pinned) back to the very TOP and drop it."
step drag-first; wait_marker UNITYQT_LAUNCHER_DRAG '"event":"drop'
cat <<'EOF'
 5. Drag any pinned icon right, out onto the desktop, and hold it there:
    the gap in the launcher closes. Bring it back over a DIFFERENT place in
    the launcher: a gap opens there. Drag it out to the desktop again and
    release it there: it returns to its original place (order unchanged).
EOF
step outside-release; wait_marker UNITYQT_LAUNCHER_DRAG '"event":"cancel'
echo " 6. Drag any pinned icon to another place and, still holding it, press Escape."
step escape; wait_marker UNITYQT_LAUNCHER_DRAG '"event":"cancel'
cat <<'EOF'
 7. Open System Settings > General Behavior (Workspace Behavior > General
    Behavior) and drag "Animation speed" fully to the SLOW end; Apply.
    Then drag any pinned icon over two places and release it where it started.
EOF
step slow; wait_marker UNITYQT_LAUNCHER_DRAG '"event":"drop'
cat <<'EOF'
 8. Set "Animation speed" to INSTANT (fully to the fast end); Apply. Drag
    an icon over two places and release it where it started (no animation).
EOF
step instant; wait_marker UNITYQT_LAUNCHER_DRAG '"event":"drop'
echo " 9. Restore \"Animation speed\" to the value you had before; Apply."
read -r -p '    Press Enter when restored: ' _
step restored
echo "AnimationDurationFactor after $(kreadconfig6 --group KDE --key AnimationDurationFactor 2>&1 || :)" >> "$dir/environment.txt"
cat <<'EOF'
10. Optional: if you have a second monitor, drag a pinned icon on that
    monitor's launcher and release it where it started.
    If your launcher has more icons than fit (it scrolls), drag an icon to
    the launcher's bottom edge and hold: it scrolls; release where it started.
EOF
read -r -p '    Press Enter when done, or to skip: ' _
step optional
echo; echo "Measuring the launcher at rest for 20 s; do not touch anything."
sleep 2
measure_idle candidate-idle-after 20
journal | grep UNITYQT_LAUNCHER_PINS | tail -n 1 > "$run/pins-final.txt" || :
ask() { local a; read -r -p "$1 [yes / describe the problem]: " a; printf '%s' "$a"; }
follow=$(ask 'Did the dragged icon follow the pointer everywhere, including outside the launcher, never clipped?')
gap=$(ask 'Did neighbouring icons slide apart smoothly to show where the icon would land?')
outside=$(ask 'Did the gap close outside the launcher and reopen at the right place when you came back?')
direction=$(ask 'Were quick direction changes smooth and responsive (no jumps or lag)?')
drops=$(ask 'Did drops land where shown and keep the new order (steps 1-4)?')
cancel=$(ask 'Did releasing on the desktop and Escape put the icon back without changing the order?')
speed=$(ask 'Was the motion slower at slow speed and immediate at instant speed?')
preserved=$(ask 'Do icons, running markers, quicklists, tooltips and clicks still look and work as before?')
monitors=$(ask 'Second monitor / scrolling launcher: did it work? (yes / not applicable / describe)')
python3 - "$dir/operator.json" "$follow" "$gap" "$outside" "$direction" "$drops" "$cancel" "$speed" "$preserved" "$monitors" <<'PY'
import json,sys
keys=("follow","gap","outside","direction","drops","cancel","speed","preserved","monitors")
json.dump(dict(zip(keys,sys.argv[2:])),open(sys.argv[1],"w"),indent=2)
PY
journalctl --user --no-pager -o json "_SYSTEMD_INVOCATION_ID=$inv" | python3 -c '
import datetime,json,sys
keep=("UNITYQT_LAUNCHER_DRAG","UNITYQT_LAUNCHER_PINS","UNITYQT_RELEASE_READY","qt.qpa.wayland","QDrag","qml:")
for line in sys.stdin:
    e=json.loads(line); m=e.get("MESSAGE")
    if not isinstance(m,str) or not any(k in m for k in keep): continue
    t=datetime.datetime.fromtimestamp(int(e["__REALTIME_TIMESTAMP"])/1e6)
    print(t.strftime("%Y-%m-%dT%H:%M:%S.")+"%03d"%(t.microsecond//1000),m)
' > "$run/shell.log"
if [[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]; then echo alive > "$run/shell-alive.txt"; else echo restarted > "$run/shell-alive.txt"; fi
python3 tools/check-launcher-reorder.py --physical "$dir" | tee "$dir/result.txt"
grep -q '^RESULT PASS' "$dir/result.txt"
