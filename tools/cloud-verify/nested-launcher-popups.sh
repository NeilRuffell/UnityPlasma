#!/usr/bin/env bash
# Cloud-only nested KWin 6.7.5 integration check of the Unity launcher tooltip
# and quicklist popups. Private dbus-daemon, fresh XDG paths, headless
# (--virtual) kwin_wayland from the extracted 26.10 sysroot; pointer and
# keyboard input are injected only into that private compositor. Never run on
# a host session.
# Usage: nested-launcher-popups.sh BIN OUT
#   BIN: release (unityqt-shell), desktop-fixture, drag-driver
# Phases: "s1" 1366x768 at scale 1 (two alpha windows, one bravo window),
#         "s15" 1366x480 logical at scale 1.5 (five alpha windows: the
#         quicklist must be displaced at the output's bottom edge).
set -Eeuo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$(git -C "$HERE" rev-parse --show-toplevel)
SP=${UNITY_CLOUD_DIR:?}; S=$SP/sysroot; R=$HERE/srun
BIN=$(realpath "$1"); OUT=$2
[[ ! -e "$OUT" ]] || { echo "OUT exists" >&2; exit 1; }
mkdir -p "$OUT"; OUT=$(realpath "$OUT")
QTP=$S/usr/lib/x86_64-linux-gnu/qt6/plugins
pids=()
cleanup() {
    local i
    for ((i=${#pids[@]}-1;i>=0;i--)); do kill "${pids[i]}" 2>/dev/null || :; done; sleep 1
    for p in "${pids[@]}"; do kill -9 "$p" 2>/dev/null || :; done; pids=()
}
trap cleanup EXIT
trap 'echo "FAILED at line $LINENO" >&2' ERR
envargs() {
    local d=$1
    E=(UNITY_CLOUD_DIR="$SP" HOME="$d/home" XDG_RUNTIME_DIR="$d/rt" XDG_CONFIG_HOME="$d/home/.config"
       XDG_DATA_HOME="$d/home/.local/share" XDG_CACHE_HOME="$d/home/.cache" XDG_DATA_DIRS="$S/usr/share:/usr/share"
       XDG_CONFIG_DIRS="$S/etc/xdg" PATH=/usr/bin:/bin DBUS_SESSION_BUS_ADDRESS="unix:path=$d/rt/bus"
       QT_PLUGIN_PATH="$QTP" QML_IMPORT_PATH="$S/usr/lib/x86_64-linux-gnu/qt6/qml" XKB_CONFIG_ROOT=/usr/share/X11/xkb
       LANG=C.UTF-8 FONTCONFIG_FILE=/etc/fonts/fonts.conf)
}
nenv() { local d=$1; shift; envargs "$d"; exec env -i "${E[@]}" "$@"; }
client() {
    local d=$1; shift
    envargs "$d"
    E+=(WAYLAND_DISPLAY=wayland-uq QT_QPA_PLATFORM=wayland QT_QUICK_BACKEND=software
        UNITY_HOST_BUS=unix:path=/nonexistent/host-bus UNITYQT_TEST_SOCKET="$d/rt/wayland-uq"
        UNITYQT_HOST_SOCKET=/nonexistent/host-wayland
        QT_MESSAGE_PATTERN="%{time yyyy-MM-ddTHH:mm:ss.zzz} %{message}" QT_LOGGING_RULES="unityqt.popups.debug=true")
    exec env -i "${E[@]}" "$R" "$@"
}
wait_for() { # file pattern seconds
    local i
    for ((i=0;i<$3*4;i++)); do grep -q -- "$2" "$1" 2>/dev/null && return 0; sleep .25; done
    echo "timeout waiting for $2 in $1" >&2; return 1
}

# Stage: panel + launcher QML from the checkout; no launcher art in the cloud.
st=$OUT/stage; mkdir -p "$st/launcher/generated"
python3 "$SRC/tools/stage-panel.py" "$st/panel" > /dev/null
cp "$SRC"/standalone/StandalonePanel.qml "$st/panel/contents/ui/"
cp "$SRC"/containments/launcher/contents/ui/*.qml "$SRC"/standalone/StandaloneLauncher.qml "$SRC"/standalone/LauncherMediaPlayers.qml "$SRC"/standalone/StandaloneDash.qml "$SRC"/standalone/StandaloneDesktop.qml "$st/launcher/"
echo 'var files = {};' > "$st/launcher/generated/assets.js"
python3 - "$st/wall.png" <<'PY'
import struct,sys,zlib
raw=b"".join(b"\0"+bytes((60,40,80))*64 for _ in range(64))
c=lambda t,d:struct.pack(">I",len(d))+t+d+struct.pack(">I",zlib.crc32(t+d)&0xffffffff)
open(sys.argv[1],"wb").write(b"\x89PNG\r\n\x1a\n"+c(b"IHDR",struct.pack(">IIBBBBB",64,64,8,2,0,0,0))+c(b"IDAT",zlib.compress(raw))+c(b"IEND",b""))
PY
{ git -C "$SRC" rev-parse HEAD; git -C "$SRC" status --porcelain; sha256sum "$BIN"/*; } > "$OUT/environment.txt"

phase() { # NAME WIDTH HEIGHT SCALE ALPHA-WINDOWS BRAVO-WINDOWS
    local name=$1 w=$2 h=$3 scale=$4 na=$5 nb=$6
    local d=$OUT/$name; mkdir -p "$d/home/.config" "$d/rt"; chmod 700 "$d/rt"
    printf '<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN" "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">\n<busconfig><type>session</type><listen>unix:path=%s</listen><auth>EXTERNAL</auth><policy context="default"><allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/><allow own="*"/></policy></busconfig>\n' "$d/rt/bus" > "$d/bus.conf"
    printf '[Desktop]\nWallpaper=%s\n' "$st/wall.png" > "$d/home/.config/unityqt-desktop.ini"
    # The virtual output's mode is physical pixels; seed the scale by connector name.
    local pw ph; pw=$(python3 -c "print(round($w*$scale))"); ph=$(python3 -c "print(round($h*$scale))")
    python3 - "$d/home/.config/kwinoutputconfig.json" "$scale" <<'PY'
import json,sys
json.dump([{"name":"outputs","data":[{"connectorName":"Virtual-0","scale":float(sys.argv[2]),"transform":"Normal"}]},
           {"name":"setups","data":[{"lidClosed":False,"outputs":[{"outputIndex":0,"enabled":True,"position":{"x":0,"y":0},"priority":0,"replicationSource":""}]}]}],
          open(sys.argv[1],"w"))
PY
    ( nenv "$d" "$R" "$S/usr/bin/dbus-daemon" --config-file="$d/bus.conf" --nofork > "$d/dbus.log" 2>&1 ) & pids+=($!)
    for ((i=0;i<40;i++)); do [[ -S "$d/rt/bus" ]] && break; sleep .1; done
    ( nenv "$d" KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 KWIN_FORCE_OWN_QPA=1 KWIN_COMPOSE=Q \
        "$R" "$S/usr/bin/kwin_wayland" --virtual --width "$pw" --height "$ph" \
        --no-lockscreen --socket wayland-uq > "$d/kwin.log" 2>&1 ) & pids+=($!)
    wait_for "$d/kwin.log" "Accepting client connections" 20
    ( client "$d" "$BIN/release" --isolated-smoke "$st/panel/contents/ui" "$st/launcher" > "$d/shell.log" 2>&1 ) & pids+=($!)
    wait_for "$d/shell.log" "UNITYQT_LAUNCHER_DESKTOP" 30
    local i
    for ((i=1;i<=na;i++)); do
        ( client "$d" "$BIN/desktop-fixture" org.unityqt.alpha "UnityQt Popup Alpha $i" "$d/fixture-stop" > "$d/fixture-a$i.log" 2>&1 ) & pids+=($!)
        wait_for "$d/fixture-a$i.log" UNITYQT_DESKTOP_FIXTURE_SHOWN 20
    done
    for ((i=1;i<=nb;i++)); do
        ( client "$d" "$BIN/desktop-fixture" org.unityqt.bravo "UnityQt Popup Bravo $i" "$d/fixture-stop" > "$d/fixture-b$i.log" 2>&1 ) & pids+=($!)
        wait_for "$d/fixture-b$i.log" UNITYQT_DESKTOP_FIXTURE_SHOWN 20
    done
    sleep 1.5
    local n=0
    dump() { # LABEL: KWin stacking order (independent compositor geometry)
        n=$((n+1))
        cat > "$d/dump.js" <<JS
(function(){var o=[];for (var w of workspace.stackingOrder) o.push({caption:w.caption,deleted:!!w.deleted,popup:w.popupWindow,dock:w.dock,active:w.active,x:w.x,y:w.y,w:w.width,h:w.height});
var s=workspace.screens[0];console.log("UQPOPUP_DUMP $1 "+JSON.stringify({screen:{x:s.geometry.x,y:s.geometry.y,w:s.geometry.width,h:s.geometry.height,scale:s.devicePixelRatio},windows:o}));})();
JS
        local id
        id=$( (envargs "$d"; exec env -i "${E[@]}" gdbus call --session --dest org.kde.KWin --object-path /Scripting \
            --method org.kde.kwin.Scripting.loadScript "$d/dump.js" "uqpopup$n") | grep -o '[0-9]\+' | head -1)
        ( envargs "$d"; exec env -i "${E[@]}" gdbus call --session --dest org.kde.KWin --object-path "/Scripting/Script$id" --method org.kde.kwin.Script.run ) > /dev/null
        sleep .5
        ( envargs "$d"; exec env -i "${E[@]}" gdbus call --session --dest org.kde.KWin --object-path /Scripting --method org.kde.kwin.Scripting.unloadScript "uqpopup$n" ) > /dev/null
        echo "$1 $(date +%H:%M:%S.%3N)" >> "$d/steps.txt"
    }
    # One persistent fake pointer for the whole phase, like a physical mouse:
    # KWin does not carry pointer focus (leave/enter) across separate
    # fake-input devices, so a driver per step would lose the leave events.
    coproc DRV { client "$d" "$BIN/drag-driver" -; }
    pids+=("$DRV_PID")
    drive() {
        local ack
        echo "$*" >&"${DRV[1]}"
        read -r -t 30 ack <&"${DRV[0]}" && [[ $ack == ok ]] || { echo "drive $* failed" >&2; return 1; }
    }
    # Launcher dock geometry from KWin, then the launcher's own tile layout:
    # dash centre 32; four fixed tiles, then live groups (pitch 59, first at 300).
    dump initial
    local dock_y
    dock_y=$(python3 - "$d/kwin.log" <<'PY'
import json,sys
for line in open(sys.argv[1],errors="replace"):
    if "UQPOPUP_DUMP initial " in line:
        data=json.loads(line.split("UQPOPUP_DUMP initial ",1)[1])
        print(min(w["y"] for w in data["windows"] if w["dock"] and w["w"]==64))
PY
)
    local dash=$((dock_y+32)) alpha=$((dock_y+327)) bravo=$((dock_y+386))
    echo "dock_y=$dock_y dash=$dash alpha=$alpha bravo=$bravo" > "$d/positions.txt"
    drive m 32 "$dash" s 900;              dump tooltip-dash-delayed
    drive m 32 "$alpha" s 200;             dump tooltip-alpha-immediate
    # Pointer inside the tooltip window's horizontal extent, over the tile:
    # an input-transparent tooltip causes no leave/enter oscillation.
    drive m 55 "$alpha" s 300 m 54 "$((alpha+3))" s 300 m 56 "$((alpha-3))" s 600; dump tooltip-overlap
    drive m 700 300 s 400;                 dump tooltip-left-launcher
    drive m 32 "$alpha" s 150 P s 60 R s 600; dump quicklist-open
    drive k 108 s 150 k 108 s 300;         dump quicklist-keys
    drive k 1 s 500;                       dump quicklist-escape
    drive m 32 "$alpha" s 150 P s 60 R s 600 k 108 s 150 k 108 s 150 k 28 s 900
    dump quicklist-window-activated
    touch "$d/fixture-stop"; sleep 1
    cleanup
}
phase s1 1366 768 1 2 1
phase s15 1366 480 1.5 5 0
python3 "$SRC/tools/check-launcher-popups.py" --nested "$OUT"
