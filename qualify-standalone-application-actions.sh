#!/usr/bin/env bash
# Consolidated physical qualification of the generic Plasma application actions
# in Unity launcher quicklists (docs/application-actions.md): Open New Window,
# Places, Recent Files, media controls and Mute, plus the existing quicklist
# behaviour they must not disturb.
# Run inside a UnityQt login after update-standalone.sh. Shell-only change: no
# login maintenance or re-login. No input is injected and no application is
# launched by this script: the operator uses their own applications while the
# script waits for the shell's journal markers. No KWin popup snapshots are
# taken (so KWin's 600 ms popup fade cannot affect any sample).
# Evidence: build capabilities, host offscreen fixture at 1-2 scale, shell
# journal markers, operator answers; one ZIP in $HOME, checked by
# tools/check-application-actions.py --physical.
# Usage: qualify-standalone-application-actions.sh [--recent]
#   --recent  targeted run: activity-manager state, the automated fixture and
#             the Recent Files step only (other live steps are not repeated).
set -euo pipefail
cd "$(dirname "$0")"
target=all
if [[ ${1:-} == --recent ]]; then target=recent; elif [[ $# != 0 ]]; then echo "Usage: $0 [--recent]" >&2; exit 2; fi
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]] || { echo "Run inside the UnityQt session." >&2; exit 1; }
mkdir -p evidence sandbox
dir=$(mktemp -d "$PWD/evidence/standalone-application-actions-XXXXXXXX")
run=$dir/run; mkdir -p "$run"
archive="$HOME/unityplasma-${dir##*/}.zip"
pids=()
finish() {
    rc=$?
    trap - EXIT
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
    dpkg-query -W kwin-wayland plasma-workspace libkmpris6 kactivitymanagerd libplasmaactivitiesstats1 libplasmaactivities7 \
        libplasmaactivitiesstats-dev libkf6pulseaudioqt5 libkf6pulseaudioqt-dev pipewire-pulse pulseaudio 2>&1 || :
} > "$dir/environment.txt"
if [[ $(cat "$root/revision" 2>/dev/null) != "$(git rev-parse HEAD)" ]]; then
    echo "Installed shell is not this revision; run update-standalone.sh first. See environment.txt." | tee "$dir/result.txt"
    exit 1
fi

echo "$target" > "$dir/target.txt"
# 1. Capabilities of the installed runtime (all optional at build time).
{
    ldd "$root/unityqt-shell" | grep -Ei 'PlasmaActivitiesStats|PlasmaActivities\.so|PulseAudioQt' || :
    qml=$(qtpaths6 --query QT_INSTALL_QML 2>/dev/null || echo /usr/lib/x86_64-linux-gnu/qt6/qml)
    ls "$qml/org/kde/plasma/private/mpris/qmldir" 2>&1 || :
    ls "$root/launcher/contents/ui/LauncherMediaPlayers.qml" 2>&1 || :
} > "$dir/capabilities.txt"
# Activity-manager state (read-only): the daemon's answers, its activity list in
# kactivitymanagerdrc and the saved last-used id in kactivitymanagerdstaterc.
python3 - "$dir/activity-state.json" <<'PY'
import configparser,json,os,pathlib,subprocess,sys
def call(m):
    r=subprocess.run(["busctl","--user","--json=short","call","org.kde.ActivityManager","/ActivityManager/Activities",
                      "org.kde.ActivityManager.Activities",m],capture_output=True,text=True,timeout=10)
    return json.loads(r.stdout)["data"][0] if r.returncode==0 else "error: "+r.stderr.strip()
def ini(path,group,key=None):
    c=configparser.RawConfigParser(strict=False); c.optionxform=str
    try: c.read(path)
    except configparser.Error as e: return "unreadable: %s"%e
    if not c.has_section(group): return None if key else []
    return c.get(group,key,fallback=None) if key else list(c[group].keys())
cfg=pathlib.Path(os.environ.get("XDG_CONFIG_HOME") or pathlib.Path.home()/".config")
st=pathlib.Path(os.environ.get("XDG_STATE_HOME") or pathlib.Path.home()/".local/state")
state={"daemonCurrent":call("CurrentActivity"),"daemonActivities":call("ListActivities"),
       "configActivities":ini(cfg/"kactivitymanagerdrc","activities"),
       "savedCurrent":ini(st/"kactivitymanagerdstaterc","main","currentActivity"),
       "legacySavedCurrent":ini(cfg/"kactivitymanagerdrc","main","currentActivity")}
json.dump(state,open(sys.argv[1],"w"),indent=2)
PY

# 2. Host offscreen fixture (evidence level: fixture), five scales, private
#    session bus, fresh XDG paths, the real kactivitymanagerd on that bus and,
#    when the pulseaudio daemon is installed, a private sound server with one
#    pacat stream. Its only launches are the fixtures' own marker commands.
cmake -S . -B build/standalone -DUNITY_STANDALONE_TEST=ON > "$dir/fixture-configure.log" 2>&1
fixture_rc=0
if cmake --build build/standalone --target application-actions-test -j2 > "$dir/fixture-build.log" 2>&1; then
    fixture=$(mktemp -d "$PWD/sandbox/application-actions-fixture-XXXXXXXX")
    mkdir -p "$fixture/ui"
    cp standalone/LauncherMediaPlayers.qml "$fixture/ui/"
    printf '{"screens":[{"name":"eDP-1","x":0,"y":0,"width":1366,"height":768,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1}]}\n' > "$fixture/screens.json"
    kamd=$(ls /usr/lib/*/libexec/kactivitymanagerd /usr/libexec/kactivitymanagerd 2>/dev/null | head -n 1 || :)
    for scale in 1 1.25 1.5 1.75 2; do
        d=$fixture/run-$scale; mkdir -p "$d/config" "$d/data/applications" "$d/cache" "$d/rt" "$d/out"; chmod 700 "$d/rt"
        for f in tests/fixtures/application-actions/*.desktop.in; do
            n=$(basename "$f" .in); sed "s|@MARKER@|$d/marker|g" "$f" > "$d/data/applications/$n"
        done
        activity=$(cat /proc/sys/kernel/random/uuid); stale=$(cat /proc/sys/kernel/random/uuid)
        mkdir -p "$d/state"
        printf '[activities]\n%s=Fixture Activity\n' "$activity" > "$d/config/kactivitymanagerdrc"
        printf '[main]\ncurrentActivity=%s\n' "$stale" > "$d/state/kactivitymanagerdstaterc"
        cat > "$d/inner.sh" <<'SH'
set -u
d=$1 scale=$2 kamd=$3 out=$4 ui=$5
[[ -n $kamd ]] && { "$kamd" > "$d/kamd.log" 2>&1 & }
stream=0
if command -v pulseaudio >/dev/null && command -v pacat >/dev/null; then
    export PULSE_RUNTIME_PATH=$d/rt/pulse PULSE_SERVER=unix:$d/rt/pulse/native PULSE_STATE_PATH=$d/pulse-state
    pulseaudio -n --daemonize=no --exit-idle-time=-1 --disable-shm=yes --use-pid-file=no --system=no \
        --load=module-native-protocol-unix --load="module-null-sink sink_name=fixture" > "$d/pulse.log" 2>&1 &
    for _ in $(seq 50); do [[ -S $d/rt/pulse/native ]] && break; sleep .1; done
    pacat --playback --device=fixture /dev/zero > "$d/pacat.log" 2>&1 &
    stream=$!
    sleep 1
fi
sleep 1
timeout 180 build/standalone/application-actions-test "$ui" "$d/out" "$d/marker" "$stream"
rc=$?
kill $(jobs -p) 2>/dev/null
exit $rc
SH
        env -u DBUS_SESSION_BUS_ADDRESS -u WAYLAND_DISPLAY -u DISPLAY -u PULSE_SERVER HOME="$d" XDG_CONFIG_HOME="$d/config" \
            XDG_DATA_HOME="$d/data" XDG_CACHE_HOME="$d/cache" XDG_RUNTIME_DIR="$d/rt" XDG_STATE_HOME="$d/state" \
            UNITYQT_FIXTURE_ACTIVITY="$activity" \
            QT_QPA_PLATFORM="offscreen:configfile=$fixture/screens.json" QT_SCALE_FACTOR=$scale QT_QUICK_BACKEND=software \
            dbus-run-session -- bash "$d/inner.sh" "$d" "$scale" "$kamd" "$dir" "$fixture/ui" \
            > "$dir/fixture-$scale.log" 2>&1 || fixture_rc=1
    done
    rm -rf "$fixture"
else
    echo "application-actions-test was not built: libplasmaactivitiesstats-dev, libplasmaactivities-dev or libkf6pulseaudioqt-dev missing" \
        | tee "$dir/fixture-summary.txt"
    fixture_rc=1
fi
grep -h '^RESULT\|^SKIP' "$dir"/fixture-*.log 2>/dev/null | tee -a "$dir/fixture-summary.txt" || :

# 3. Live session: the operator's own applications, generic steps.
inv=$(systemctl --user show "$unit" -p InvocationID --value)
journal() { journalctl --user --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$inv"; }
# Waits for one more journal line containing $1 (and $2 when given).
wait_marker() {
    local tag=$1 filter=${2:-} before after i
    before=$(journal | grep -- "$tag" | grep -c -- "$filter" || :)
    for ((i=0;i<900;i++)); do
        after=$(journal | grep -- "$tag" | grep -c -- "$filter" || :)
        (( after > before )) && return 0
        sleep .2
    done
    echo "  (timed out waiting; continuing)"; return 1
}
step() { date +%Y-%m-%dT%H:%M:%S.%3N | sed "s/^/$1 /" >> "$run/steps.txt"; }
cat <<'EOF'

Use your own applications. Each step names the capability, not an application;
examples are only suggestions. The script continues by itself when the shell
reports the step; press Enter to skip a step you cannot do.
EOF
if [[ $target == all ]]; then
cat <<'EOF'
 1. Open a file manager window (for example Dolphin). Right-click its launcher
    icon: expect "Open New Window" and a "Places" group. Click "Open New Window".
EOF
step 1; wait_marker UNITYQT_APPLICATION_ACTION_ACTIVATE new-instance
echo " 2. Right-click the file manager icon again and click a place (for example Home)."
step 2; wait_marker UNITYQT_APPLICATION_ACTION_ACTIVATE "place:"
fi
cat <<'EOF'
 3. The shell has selected a current activity (see activity-state.json).
    In an application that records recent files (for example a text editor),
    open a file, keep the application running, then right-click its icon:
    expect "Recent Files". Click one of the listed files.
EOF
step 3; wait_marker UNITYQT_APPLICATION_ACTION_ACTIVATE "recent:"
if [[ $target == all ]]; then
cat <<'EOF'
 4. Start playback in a media-capable application (a music player, or a video
    in a browser with a single window). Right-click its icon: expect Previous
    Track / Pause / Next Track / Stop and "Mute". Click "Pause".
EOF
step 4; wait_marker UNITYQT_APPLICATION_ACTION_ACTIVATE "media:playpause"
echo " 5. Right-click it again: the row now reads \"Play\". Click \"Play\"."
step 5; wait_marker UNITYQT_APPLICATION_ACTION_ACTIVATE "media:playpause"
echo " 6. While it plays sound, right-click it and click \"Mute\"; then right-click again (Mute is ticked) and click it to unmute."
step 6; wait_marker UNITYQT_APPLICATION_ACTION_ACTIVATE "audio:mute"; wait_marker UNITYQT_APPLICATION_ACTION_ACTIVATE "audio:mute"
cat <<'EOF'
 7. Right-click an application that already offers its own new-window action
    (for example a web browser): its own action is listed and there is no
    second "Open New Window". Right-click a pinned application that is not
    running: no "Open New Window", media or Mute rows. Close both quicklists.
EOF
read -r -p '    Press Enter here when done: ' _
step 7
cat <<'EOF'
 8. Existing behaviour: hover tooltips, an application's own actions, window
    rows (two or more windows), Lock/Unlock, Quit, and dragging a pin to
    reorder it.
EOF
read -r -p '    Press Enter here when done: ' _
step 8
fi
# Existing activity history (read-only, counts only: no file names leave the
# machine): resources per recording application in the current activity, from
# the activity manager's own database. The checker requires every quicklist of
# an application with such history (and no Places group) to list Recent Files.
python3 - "$dir/activity-history.json" <<'PY'
import json,os,pathlib,sqlite3,subprocess,sys
r=subprocess.run(["busctl","--user","--json=short","call","org.kde.ActivityManager","/ActivityManager/Activities",
                  "org.kde.ActivityManager.Activities","CurrentActivity"],capture_output=True,text=True,timeout=10)
current=json.loads(r.stdout)["data"][0] if r.returncode==0 else ""
db=pathlib.Path(os.environ.get("XDG_DATA_HOME") or pathlib.Path.home()/".local/share")/"kactivitymanagerd/resources/database"
out={"currentActivity":current,"database":db.exists(),"agents":{},"otherActivities":0}
try:
    con=sqlite3.connect(f"file:{db}?mode=ro",uri=True,timeout=5)
    for agent,n in con.execute("SELECT initiatingAgent,COUNT(*) FROM ResourceScoreCache WHERE usedActivity=? GROUP BY initiatingAgent",(current,)):
        out["agents"][agent]=n
    out["otherActivities"]=con.execute("SELECT COUNT(*) FROM ResourceScoreCache WHERE usedActivity<>?",(current,)).fetchone()[0]
except Exception as e:
    out["error"]=str(e)
json.dump(out,open(sys.argv[1],"w"),indent=2)
PY
ask() { local a; read -r -p "$1 [yes / skipped / describe the problem]: " a; printf '%s' "$a"; }
newinstance=skipped places=skipped media=skipped mute=skipped redundant=skipped preserved=skipped appearance=skipped
if [[ $target == all ]]; then
newinstance=$(ask 'Step 1: did "Open New Window" open a second window of the file manager?')
places=$(ask 'Step 2: did the place open in that file manager?')
media=$(ask 'Steps 4-5: did playback pause and resume, and did the label follow (Pause/Play)?')
mute=$(ask 'Step 6: was the application muted and then audible again?')
redundant=$(ask 'Step 7: no duplicate "Open New Window", and no new-instance/media/Mute rows for a pinned, not running application?')
preserved=$(ask 'Step 8: did tooltips, application actions, window rows, Lock/Unlock, Quit and pin reordering behave as before?')
appearance=$(ask 'Did the new rows look like ordinary Unity quicklist rows (headings greyed, ticks for Mute)?')
fi
recent=$(ask 'Step 3: did the recent file open in that application?')
python3 - "$dir/operator.json" "$newinstance" "$places" "$recent" "$media" "$mute" "$redundant" "$preserved" "$appearance" <<'PY'
import json,sys
keys=("newinstance","places","recent","media","mute","redundant","preserved","appearance")
json.dump(dict(zip(keys,sys.argv[2:])),open(sys.argv[1],"w"),indent=2)
PY
journalctl --user --no-pager -o json "_SYSTEMD_INVOCATION_ID=$inv" | python3 -c '
import datetime,json,sys
keep=("UNITYQT_QUICKLIST_","UNITYQT_APPLICATION_","UNITYQT_ACTIVITY_","UNITYQT_LAUNCHER_PINS","UNITYQT_RELEASE_READY","UNITYQT_LAUNCHER_TOOLTIP")
for line in sys.stdin:
    e=json.loads(line); m=e.get("MESSAGE")
    if not isinstance(m,str) or not any(k in m for k in keep): continue
    t=datetime.datetime.fromtimestamp(int(e["__REALTIME_TIMESTAMP"])/1e6)
    print(t.strftime("%Y-%m-%dT%H:%M:%S.")+"%03d"%(t.microsecond//1000),m)
' > "$run/shell.log"
if [[ $(systemctl --user show "$unit" -p InvocationID --value) == "$inv" ]]; then echo alive > "$run/shell-alive.txt"; else echo restarted > "$run/shell-alive.txt"; fi
printf '%s\n' "$fixture_rc" > "$dir/fixture-exit.txt"
python3 tools/check-application-actions.py --physical "$dir" | tee "$dir/result.txt"
