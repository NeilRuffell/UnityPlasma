#!/usr/bin/env bash
# Cloud-only nested KWin 6.7.5 integration qualification of the panel drag.
# Everything runs against a private dbus-daemon, a fresh XDG runtime/config and
# a headless (--virtual) kwin_wayland from the extracted 26.10 sysroot. Input is
# injected only into that private compositor. Never run on a host session.
# Usage: nested-panel-drag.sh BIN OUT
#   BIN: unityqt-window-drag.so, release (unityqt-shell), fixture, drag-driver,
#        stage/{panel,launcher}/contents/ui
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

# Private environment for one phase directory. Background processes are started
# with "exec" in a subshell so $! is the process itself and cleanup reaches it.
envargs() {
    local d=$1
    E=(UNITY_CLOUD_DIR="$SP" HOME="$d/home" XDG_RUNTIME_DIR="$d/rt" XDG_CONFIG_HOME="$d/home/.config"
       XDG_DATA_HOME="$d/home/.local/share" XDG_CACHE_HOME="$d/home/.cache" XDG_DATA_DIRS="$S/usr/share:/usr/share"
       XDG_CONFIG_DIRS="$S/etc/xdg" PATH=/usr/bin:/bin DBUS_SESSION_BUS_ADDRESS="unix:path=$d/rt/bus"
       QT_PLUGIN_PATH="$QTP" QML_IMPORT_PATH="$S/usr/lib/x86_64-linux-gnu/qt6/qml" XKB_CONFIG_ROOT=/usr/share/X11/xkb
       LANG=C.UTF-8 FONTCONFIG_FILE=/etc/fonts/fonts.conf)
}
nenv() { local d=$1; shift; envargs "$d"; exec env -i "${E[@]}" "$@"; }
clientargs() {
    local d=$1
    envargs "$d"
    E+=(WAYLAND_DISPLAY=wayland-uq QT_QPA_PLATFORM=wayland QT_QUICK_BACKEND=software
        UNITY_HOST_BUS=unix:path=/nonexistent/host-bus UNITYQT_TEST_SOCKET="$d/rt/wayland-uq"
        UNITYQT_HOST_SOCKET=/nonexistent/host-wayland QT_LOGGING_RULES="${UNITY_NESTED_QT_LOGGING:-}")
}
client() { local d=$1; shift; clientargs "$d"; exec env -i "${E[@]}" "$R" "$@"; }
bus() { local d=$1; shift; ( nenv "$d" "$R" "$S/usr/bin/dbus-send" --session --print-reply "$@" 2>&1 ) || :; }
wait_for() { # file pattern seconds
    for ((i=0;i<$3*4;i++)); do grep -q -- "$2" "$1" 2>/dev/null && return 0; sleep .25; done
    echo "timeout waiting for $2 in $1" >&2; return 1
}
start_kwin() { # PHASE_DIR extra-env...
    local d=$1; shift
    mkdir -p "$d/home/.config" "$d/rt"; chmod 700 "$d/rt"
    printf '<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN" "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">\n<busconfig><type>session</type><listen>unix:path=%s</listen><auth>EXTERNAL</auth><policy context="default"><allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/><allow own="*"/></policy></busconfig>\n' "$d/rt/bus" > "$d/bus.conf"
    ( nenv "$d" "$R" "$S/usr/bin/dbus-daemon" --config-file="$d/bus.conf" --nofork > "$d/dbus.log" 2>&1 ) & pids+=($!)
    for ((i=0;i<40;i++)); do [[ -S "$d/rt/bus" ]] && break; sleep .1; done
    # KWIN_WAYLAND_NO_PERMISSION_CHECKS: nested only, for fake input and scripting.
    ( nenv "$d" "$@" KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 KWIN_FORCE_OWN_QPA=1 KWIN_COMPOSE=Q \
        QT_LOGGING_RULES="unityqt.windowdrag=true" "$R" "$S/usr/bin/kwin_wayland" --virtual --width 1366 --height 768 \
        --no-lockscreen --socket wayland-uq > "$d/kwin.log" 2>&1 ) & pids+=($!)
    wait_for "$d/kwin.log" "Accepting client connections" 20
}
plugins() { # PHASE_DIR -> loaded/available plugin lists
    local d=$1
    { echo "== LoadedPlugins"; bus "$d" --dest=org.kde.KWin /Plugins org.freedesktop.DBus.Properties.Get string:org.kde.KWin.Plugins string:LoadedPlugins
      echo "== AvailablePlugins"; bus "$d" --dest=org.kde.KWin /Plugins org.freedesktop.DBus.Properties.Get string:org.kde.KWin.Plugins string:AvailablePlugins
      echo "== Version"; bus "$d" --dest=org.kde.KWin /org/unityqt/WindowDrag org.unityqt.KWin.WindowDrag1.Version; } > "$d/plugins.txt"
}
snapshot() { # PHASE_DIR NAME: read-only scripting snapshot (same script as the physical tool)
    local d=$1 n=$2 marker="UNITYQT_DRAGSNAP_$2_$RANDOM" id
    python3 - "$SRC/tools/live-panel-drag-snapshot.py" "$marker" > "$d/$n.js" <<'PY'
import re,sys
src=open(sys.argv[1]).read()
script=re.search(r'script="""(.*?)"""%marker',src,re.S).group(1)
print(script.replace("%s",sys.argv[2],1))
PY
    id=$(bus "$d" --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript string:"$d/$n.js" string:"$marker" | awk '/int32/{print $2}')
    bus "$d" --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run > /dev/null
    wait_for "$d/kwin.log" "$marker " 5
    bus "$d" --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.unloadScript string:"$marker" > /dev/null
    grep -- "$marker " "$d/kwin.log" | tail -1 | sed "s/.*$marker //" > "$d/$n.json"
}
maximize() { # PHASE_DIR: re-maximize the active window via a one-shot script
    local d=$1 marker="UNITYQT_MAX_$RANDOM" id
    printf 'workspace.activeWindow.setMaximize(true,true);console.log("%s");\n' "$marker" > "$d/max.js"
    id=$(bus "$d" --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript string:"$d/max.js" string:"$marker" | awk '/int32/{print $2}')
    bus "$d" --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run > /dev/null
    wait_for "$d/kwin.log" "$marker" 5; sleep .5
    bus "$d" --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.unloadScript string:"$marker" > /dev/null
}
drive() { local d=$1; shift; ( client "$d" "$BIN/drag-driver" "$@" ); }
start_shell() {
    local d=$1
    printf '[Desktop]\nWallpaper=%s\n' "$BIN/wall.png" > "$d/home/.config/unityqt-desktop.ini"
    ( client "$d" "$BIN/release" --isolated-smoke "$BIN/stage/panel/contents/ui" "$BIN/stage/launcher/contents/ui" > "$d/shell.log" 2>&1 ) & pids+=($!)
    wait_for "$d/shell.log" "UNITYQT_PANEL_DRAG_\(AVAILABLE\|UNAVAILABLE\)" 30
    # The minimal cloud stage has no generated launcher art, so the launcher never
    # reports allTilesReady (UNITYQT_RELEASE_READY); the panel is what is tested.
    sleep 3
}
start_fixture() {
    local d=$1; mkdir -p "$d/fixture"
    ( client "$d" "$BIN/fixture" "$d/fixture" > "$d/fixture.log" 2>&1 ) & pids+=($!)
    wait_for "$d/fixture.log" UNITYQT_FIXTURE_HEARTBEAT 20
}
python3 - "$BIN/wall.png" <<'PY'
import struct,sys,zlib
raw=b"".join(b"\0"+bytes((60,40,80))*64 for _ in range(64))
c=lambda t,d:struct.pack(">I",len(d))+t+d+struct.pack(">I",zlib.crc32(t+d)&0xffffffff)
open(sys.argv[1],"wb").write(b"\x89PNG\r\n\x1a\n"+c(b"IHDR",struct.pack(">IIBBBBB",64,64,8,2,0,0,0))+c(b"IDAT",zlib.compress(raw))+c(b"IEND",b""))
PY
{ git -C "$SRC" rev-parse HEAD; sha256sum "$BIN"/unityqt-window-drag.so "$BIN"/release; grep -ao "org.kde.kwin.PluginFactoryInterface[0-9.]*" "$BIN/unityqt-window-drag.so" | sort -u || :; } > "$OUT/environment.txt"

# Phase 1: UnityQt session environment (plugin path + gate), full gesture set.
d=$OUT/unityqt; mkdir -p "$d/plug/kwin/plugins"; cp "$BIN/unityqt-window-drag.so" "$d/plug/kwin/plugins/"
start_kwin "$d" QT_PLUGIN_PATH="$d/plug:$QTP" UNITYQT_KWIN_WINDOW_DRAG=1
plugins "$d"; start_shell "$d"; start_fixture "$d"; sleep 1
snapshot "$d" s0
# g1: press right of the (empty) menu area, drag below the panel, move, release.
drive "$d" m 683 12 s 300 p s 120 m 684 16 s 60 m 686 22 s 60 m 688 30 s 300 m 700 80 s 120 m 760 200 s 120 m 800 300 s 400
snapshot "$d" g1-during
drive "$d" r s 500; snapshot "$d" g1-after
maximize "$d"; snapshot "$d" g2-before
# g2: different grab point, long diagonal drag.
drive "$d" m 420 6 s 300 p s 120 m 421 14 s 60 m 423 26 s 60 m 425 40 s 300 m 380 200 s 120 m 300 420 s 400 r s 500
snapshot "$d" g2-after
maximize "$d"
# g3: Escape cancels and KWin re-maximizes.
drive "$d" m 683 12 s 300 p s 120 m 684 18 s 60 m 686 30 s 300 m 720 200 s 300 k 1 s 400
snapshot "$d" g3-during
drive "$d" r s 500
snapshot "$d" g3-after
grep -c UNITYQT_PANEL_DRAG_REQUEST "$d/shell.log" > "$d/requests-before-negatives.txt" || :
# n1: press on the indicator area and drag out: must not request a move.
drive "$d" m 1340 12 s 300 p s 120 m 1340 30 s 120 m 1300 200 s 300 r s 500
# n2: direct D-Bus caller while the shell holds the panel grab: wrong caller.
uuid=$(python3 -c "import json,sys;print([w for w in json.load(open(sys.argv[1]))['windows'] if w['active']][0]['id'])" "$d/g3-after.json")
drive "$d" m 683 12 s 200 p s 200
bus "$d" --dest=org.kde.KWin /org/unityqt/WindowDrag org.unityqt.KWin.WindowDrag1.BeginMove string:"$uuid" > "$d/n2-direct-caller.txt"
drive "$d" r s 300
# n3: no button held, direct caller.
bus "$d" --dest=org.kde.KWin /org/unityqt/WindowDrag org.unityqt.KWin.WindowDrag1.BeginMove string:"$uuid" > "$d/n3-no-button.txt"
grep -c UNITYQT_PANEL_DRAG_REQUEST "$d/shell.log" > "$d/requests-after-negatives.txt" || :
snapshot "$d" snapshot
cleanup

# Phase 2: plugin on the path but no UnityQt gate: factory must create nothing.
d=$OUT/gate-off; mkdir -p "$d/plug/kwin/plugins"; cp "$BIN/unityqt-window-drag.so" "$d/plug/kwin/plugins/"
start_kwin "$d" QT_PLUGIN_PATH="$d/plug:$QTP"
plugins "$d"; start_shell "$d"
cleanup

# Phase 3: stock environment (no UnityQt plugin path), as ordinary Plasma KWin.
d=$OUT/stock; start_kwin "$d"; plugins "$d"
cleanup

python3 "$SRC/tools/check-panel-drag.py" --nested "$OUT"
