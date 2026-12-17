#!/usr/bin/env bash
# Cloud-only nested KWin 6.7.5 check of launcher pin reordering with the real
# Wayland drag and drop (compositor drag icon, DropArea enter/leave, drop,
# Escape and drop-elsewhere cancellation), and a cost comparison of the
# candidate launcher QML against a baseline launcher QML under identical
# injected input. Private dbus-daemon, fresh XDG paths, headless kwin_wayland
# from the 26.10 sysroot; input is injected only into that compositor.
# Usage: nested-launcher-reorder.sh BIN BASELINE_UI_DIR OUT
#   BIN: launcher-reorder-nested, drag-driver
set -Eeuo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$(git -C "$HERE" rev-parse --show-toplevel)
SP=${UNITY_CLOUD_DIR:?}; S=$SP/sysroot; R=$HERE/srun
BIN=$(realpath "$1"); BASE=$(realpath "$2"); OUT=$3
[[ ! -e "$OUT" ]] || { echo "OUT exists" >&2; exit 1; }
mkdir -p "$OUT"; OUT=$(realpath "$OUT")
pids=()
cleanup() { local p; for p in "${pids[@]}"; do kill "$p" 2>/dev/null || :; done; sleep .5; pids=(); }
trap cleanup EXIT
envargs() {
    local d=$1
    E=(UNITY_CLOUD_DIR="$SP" HOME="$d/home" XDG_RUNTIME_DIR="$d/rt" XDG_CONFIG_HOME="$d/home/.config"
       XDG_DATA_HOME="$d/home/.local/share" XDG_CACHE_HOME="$d/home/.cache" XDG_DATA_DIRS="$S/usr/share:/usr/share"
       XDG_CONFIG_DIRS="$S/etc/xdg" PATH=/usr/bin:/bin DBUS_SESSION_BUS_ADDRESS="unix:path=$d/rt/bus"
       QT_PLUGIN_PATH="$S/usr/lib/x86_64-linux-gnu/qt6/plugins" QML_IMPORT_PATH="$S/usr/lib/x86_64-linux-gnu/qt6/qml"
       XKB_CONFIG_ROOT=/usr/share/X11/xkb LANG=C.UTF-8 FONTCONFIG_FILE=/etc/fonts/fonts.conf)
}
wait_for() { local i; for ((i=0;i<$3*4;i++)); do grep -q -- "$2" "$1" 2>/dev/null && return 0; sleep .25; done; echo "timeout: $2" >&2; return 1; }
st=$OUT/candidate-ui; mkdir -p "$st/generated"
cp "$SRC"/containments/launcher/contents/ui/LauncherSurface.qml "$SRC"/standalone/StandaloneLauncher.qml "$SRC"/standalone/LauncherMediaPlayers.qml "$st/"
echo 'var files = {};' > "$st/generated/assets.js"
{ git -C "$SRC" rev-parse HEAD; git -C "$SRC" status --porcelain; sha256sum "$BIN"/* "$BASE"/*.qml "$st"/*.qml; } > "$OUT/environment.txt"

phase() { # NAME UI_DIR
    local name=$1 ui=$2 d=$OUT/$1
    mkdir -p "$d/home/.config" "$d/rt"; chmod 700 "$d/rt"
    printf '<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN" "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">\n<busconfig><type>session</type><listen>unix:path=%s</listen><auth>EXTERNAL</auth><policy context="default"><allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/><allow own="*"/></policy></busconfig>\n' "$d/rt/bus" > "$d/bus.conf"
    ( envargs "$d"; exec env -i "${E[@]}" "$R" "$S/usr/bin/dbus-daemon" --config-file="$d/bus.conf" --nofork > "$d/dbus.log" 2>&1 ) & pids+=($!)
    for ((i=0;i<40;i++)); do [[ -S "$d/rt/bus" ]] && break; sleep .1; done
    ( envargs "$d"; exec env -i "${E[@]}" KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 KWIN_FORCE_OWN_QPA=1 KWIN_COMPOSE=Q \
        "$R" "$S/usr/bin/kwin_wayland" --virtual --width 1366 --height 768 --no-lockscreen --socket wayland-uq > "$d/kwin.log" 2>&1 ) & pids+=($!)
    wait_for "$d/kwin.log" "Accepting client connections" 20
    client() { envargs "$d"; E+=(WAYLAND_DISPLAY=wayland-uq QT_QPA_PLATFORM=wayland QT_QUICK_BACKEND=software
        UNITYQT_TEST_SOCKET="$d/rt/wayland-uq" QT_MESSAGE_PATTERN="%{time yyyy-MM-ddTHH:mm:ss.zzz} %{message}"); exec env -i "${E[@]}" "$R" "$@"; }
    mkfifo "$d/fixture.in"
    ( client "$BIN/launcher-reorder-nested" "$ui" < "$d/fixture.in" > "$d/fixture.out" 2>"$d/fixture.stderr" ) & pids+=($!)
    exec {FIXIN}>"$d/fixture.in"
    wait_for "$d/fixture.out" "NESTED start" 20; sleep 1.5
    coproc DRV { client "$BIN/drag-driver" -; }
    pids+=("$DRV_PID")
    drive() { local ack; echo "$*" >&"${DRV[1]}"; read -r -t 60 ack <&"${DRV[0]}" && [[ $ack == ok ]] || { echo "drive $* failed" >&2; return 1; }; }
    mark() { echo "mark $1" >&$FIXIN; sleep .3; echo "$1 $(date +%H:%M:%S.%3N)" >> "$d/steps.txt"; }
    y() { echo $((91+59*$1)); }  # logical slot centres: dash 5..59, pins from 64, pitch 59
    sweep() { # FROM_Y TO_Y X: 4 px steps, 16 ms apart (about 60 Hz pointer)
        local a=$1 b=$2 x=$3 step=4 cmd=""; (( b<a )) && step=-4
        for ((v=a; step>0 ? v<=b : v>=b; v+=step)); do cmd+="m $x $v s 16 "; done; drive $cmd
    }
    drive m 32 "$(y 1)" s 300
    mark start; sleep 3; mark idle-before
    # 1. Drag b down to e, back up to the first slot, out of the launcher,
    #    back in at the last slot, drop.
    drive p s 50
    sweep "$(y 1)" "$(y 4)" 32; sweep "$(y 4)" "$(y 0)" 32; sweep "$(y 0)" "$(y 4)" 32; sweep "$(y 4)" "$(y 0)" 32
    drive m 150 "$(y 0)" s 16 m 300 "$(y 1)" s 400 m 150 "$(y 4)" s 16 m 32 "$(y 4)" s 400 r s 1200
    mark drag-drop
    # 2. Drag a away and press Escape over the desktop.
    drive m 32 "$(y 0)" s 300 p s 50; sweep "$(y 0)" "$(y 2)" 32
    drive m 300 "$(y 2)" s 400 k 1 s 300 r s 1200
    mark drag-escape
    # 3. Drag c to another slot, then out, release on the desktop.
    drive m 32 "$(y 2)" s 300 p s 50; sweep "$(y 2)" "$(y 4)" 32
    drive m 400 "$(y 4)" s 400 r s 1200
    mark drag-release-outside
    # 4. Hold 300 ms without moving, then drag to the first slot and drop.
    drive m 32 "$(y 3)" s 300 p s 320; sweep "$(y 3)" "$(y 0)" 32; drive s 300 r s 1200
    mark hold-drop-first
    sleep 3; mark idle-after
    echo quit >&$FIXIN; sleep 1
    exec {FIXIN}>&-
    cleanup
}
phase baseline "$BASE"
phase candidate "$st"
python3 - "$OUT" <<'PY'
import json,pathlib,re,sys
out=pathlib.Path(sys.argv[1]); rc=0
def say(ok,name,detail=""):
    global rc
    print(("PASS" if ok else "FAIL"),name,detail); rc|=0 if ok else 1
marks={}
for ph in ("baseline","candidate"):
    t=(out/ph/"fixture.out").read_text()
    marks[ph]={m.group(1):dict(frames=int(m.group(2)),maxMs=int(m.group(3)),cpuMs=float(m.group(4)))
               for m in re.finditer(r"NESTED mark (\S+) t=\d+ frames=(\d+) maxIntervalMs=(-?\d+) cpuMs=([\d.]+)",t)}
    fin=re.search(r"NESTED final pins=(\S*) writes=(\d+) dragged=(\S*)",t)
    marks[ph]["final"]=fin.groups() if fin else None
    print("INFO",ph,json.dumps(marks[ph]))
c=marks["candidate"]
ev=[json.loads(l.split("UNITYQT_LAUNCHER_DRAG ",1)[1]) for l in (out/"candidate"/"fixture.stderr").read_text().splitlines() if "UNITYQT_LAUNCHER_DRAG " in l]
fr=[json.loads(l.split("UNITYQT_LAUNCHER_DRAG_FRAMES ",1)[1]) for l in (out/"candidate"/"fixture.stderr").read_text().splitlines() if "UNITYQT_LAUNCHER_DRAG_FRAMES " in l]
kinds=[e["event"] for e in ev]
print("INFO events"," ".join(kinds))
starts=[i for i,k in enumerate(kinds) if k=="start"]
say(len(starts)==4,"four-platform-drags-started",str(len(starts)))
seg=lambda n:kinds[starts[n]:starts[n+1]] if n+1<len(starts) else kinds[starts[n]:] if n<len(starts) else []
s1=seg(0)
say("leave" in s1 and "enter" in s1 and s1[-1]=="drop" and s1.count("target")>=8,"drag1-gap-follows-leave-reenter-drop"," ".join(s1))
say(seg(1)[-1:]==["cancel"],"drag2-escape-cancels"," ".join(seg(1)))
say(seg(2)[-1:]==["cancel"] and "leave" in seg(2),"drag3-release-outside-cancels"," ".join(seg(2)))
say(seg(3)[-1:]==["drop"],"drag4-hold-drop-first"," ".join(seg(3)))
fin=c.get("final")
say(fin and fin[0]=="e,a,missing,c,d,b" and fin[1]=="2" and fin[2]=="","final-order-two-writes",str(fin))
say(len(fr)==4 and all(f["animatingTiles"]==0 and f["settledAnimatingFrames"]==0 for f in fr),"no-animation-running-when-settled",
    json.dumps([[f["animatingTiles"],f["settledAnimatingFrames"]] for f in fr]))
say(len(fr)==4 and all(f["settledFrames"]==0 for f in fr),"animations-settle-to-zero-frames",json.dumps([f["settledFrames"] for f in fr]))
say(c["idle-before"]["frames"]==0 and c["idle-after"]["frames"]==0,"idle-no-frames",
    f'{c["idle-before"]["frames"]}/{c["idle-after"]["frames"]}')
b=marks["baseline"]
for k in ("drag-drop","drag-escape","drag-release-outside","hold-drop-first"):
    print("INFO cost",k,"baseline",b.get(k),"candidate",c.get(k))
say(c["idle-after"]["cpuMs"]<=b["idle-after"]["cpuMs"]+20,"idle-cpu-not-regressed",f'{b["idle-after"]["cpuMs"]} -> {c["idle-after"]["cpuMs"]} ms in 3 s')
print("RESULT","PASS" if rc==0 else "FAIL")
sys.exit(rc)
PY
