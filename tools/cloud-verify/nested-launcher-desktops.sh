#!/usr/bin/env bash
# Cloud-only nested KWin 6.7.5 integration qualification of launcher
# virtual-desktop isolation. Private dbus-daemon, fresh XDG paths, headless
# (--virtual) kwin_wayland from the extracted 26.10 sysroot; keyboard input is
# injected only into that private compositor. Never run on a host session.
# Usage: nested-launcher-desktops.sh BIN OUT
#   BIN: release (unityqt-shell), desktop-fixture, key-driver
# The panel/launcher stage is assembled here from the checkout.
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
    # Wall-clock message times let the checker measure switch-to-indicator latency.
    E+=(WAYLAND_DISPLAY=wayland-uq QT_QPA_PLATFORM=wayland QT_QUICK_BACKEND=software
        UNITY_HOST_BUS=unix:path=/nonexistent/host-bus UNITYQT_TEST_SOCKET="$d/rt/wayland-uq"
        UNITYQT_HOST_SOCKET=/nonexistent/host-wayland
        QT_MESSAGE_PATTERN="%{time yyyy-MM-ddTHH:mm:ss.zzz} %{message}" ${UNITY_NESTED_EXTRA_ENV:-})
    exec env -i "${E[@]}" "$R" "$@"
}
bus() { local d=$1; shift; ( nenv "$d" "$R" "$S/usr/bin/dbus-send" --session --print-reply "$@" 2>&1 ) || :; }
wait_for() { # file pattern seconds
    for ((i=0;i<$3*4;i++)); do grep -q -- "$2" "$1" 2>/dev/null && return 0; sleep .25; done
    echo "timeout waiting for $2 in $1" >&2; return 1
}
now() { date +%Y-%m-%dT%H:%M:%S.%3N; }
d=$OUT/run; mkdir -p "$d/home/.config" "$d/rt"; chmod 700 "$d/rt"
printf '<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN" "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">\n<busconfig><type>session</type><listen>unix:path=%s</listen><auth>EXTERNAL</auth><policy context="default"><allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/><allow own="*"/></policy></busconfig>\n' "$d/rt/bus" > "$d/bus.conf"
# Three desktops from KWin's own configuration, as on a user's desktop.
printf '[Desktops]\nNumber=3\nRows=1\n' > "$d/home/.config/kwinrc"
( nenv "$d" "$R" "$S/usr/bin/dbus-daemon" --config-file="$d/bus.conf" --nofork > "$d/dbus.log" 2>&1 ) & pids+=($!)
for ((i=0;i<40;i++)); do [[ -S "$d/rt/bus" ]] && break; sleep .1; done
# KWIN_WAYLAND_NO_PERMISSION_CHECKS: nested only, for fake input and scripting.
( nenv "$d" KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 KWIN_FORCE_OWN_QPA=1 KWIN_COMPOSE=Q \
    "$R" "$S/usr/bin/kwin_wayland" --virtual --width 1366 --height 768 \
    --no-lockscreen --socket wayland-uq > "$d/kwin.log" 2>&1 ) & pids+=($!)
wait_for "$d/kwin.log" "Accepting client connections" 20

# Placement and state through the same helper the physical qualification uses.
PY=$(command -v python3)
helper() { ( envargs "$d"; exec env -i "${E[@]}" UNITYQT_LDT_NESTED_KWIN_LOG="$d/kwin.log" "$PY" "$SRC/tools/live-desktop-fixture.py" "$@" ); }
place() { helper place "UnityQt LDT $1" "$2" >> "$d/placements.jsonl"; }
state() { helper state "$1"; }

# Stage: panel + launcher QML from the checkout; no launcher art in the cloud.
st=$OUT/stage; mkdir -p "$st/launcher/generated"
python3 "$SRC/tools/stage-panel.py" "$st/panel" > /dev/null
cp "$SRC"/standalone/StandalonePanel.qml "$st/panel/contents/ui/"
cp "$SRC"/containments/launcher/contents/ui/*.qml "$SRC"/standalone/StandaloneLauncher.qml "$SRC"/standalone/LauncherMediaPlayers.qml "$SRC"/standalone/StandaloneDash.qml "$SRC"/standalone/StandaloneDesktop.qml "$st/launcher/"
echo 'var files = {};' > "$st/launcher/generated/assets.js"
{ git -C "$SRC" rev-parse HEAD; git -C "$SRC" status --porcelain; sha256sum "$BIN"/release "$BIN"/desktop-fixture "$BIN"/key-driver; } > "$OUT/environment.txt"

python3 - "$st/wall.png" <<'PY'
import struct,sys,zlib
raw=b"".join(b"\0"+bytes((60,40,80))*64 for _ in range(64))
c=lambda t,d:struct.pack(">I",len(d))+t+d+struct.pack(">I",zlib.crc32(t+d)&0xffffffff)
open(sys.argv[1],"wb").write(b"\x89PNG\r\n\x1a\n"+c(b"IHDR",struct.pack(">IIBBBBB",64,64,8,2,0,0,0))+c(b"IDAT",zlib.compress(raw))+c(b"IEND",b""))
PY
printf '[Desktop]\nWallpaper=%s\n' "$st/wall.png" > "$d/home/.config/unityqt-desktop.ini"
( client "$d" "$BIN/release" --isolated-smoke "$st/panel/contents/ui" "$st/launcher" > "$d/shell.log" 2>&1 ) & pids+=($!)
wait_for "$d/shell.log" "UNITYQT_DESKTOP_PROTOCOL_BOUND" 30
wait_for "$d/shell.log" "UNITYQT_LAUNCHER_DESKTOP" 30
state "$d/state-initial.json"
for f in "A1 org.unityqt.alpha" "A2 org.unityqt.alpha" "B1 org.unityqt.bravo" "C1 org.unityqt.charlie" "D1 org.unityqt.delta"; do
    set -- $f
    ( client "$d" "$BIN/desktop-fixture" "$2" "UnityQt LDT $1" "$d/fixture-stop" > "$d/fixture-$1.log" 2>&1 ) & pids+=($!)
    wait_for "$d/fixture-$1.log" UNITYQT_DESKTOP_FIXTURE_SHOWN 20
done
sleep 1
steps=$d/steps.txt; : > "$steps"
step() { echo "$1 $(now) $2" >> "$steps"; }   # NAME TIME EXPECTED-DESKTOP-INDEX:groups
settle() { sleep 1.2; }
# All five start on desktop 0. Distribute: A2,B1 -> 1; C1 -> 0 and 1; D1 -> all.
step baseline "0:alpha=2,bravo=1,charlie=1,delta=1"; settle
step distributed "0:alpha=1,charlie=1,delta=1"
place A2 1; place B1 1; place C1 0,1; place D1 all; settle
# Switch through KWin's D-Bus desktop manager (same call as the physical script).
cur1=$(python3 -c 'import json,sys;print(json.load(open(sys.argv[1]))["desktops"][1])' "$d/state-initial.json")
step dbus-switch "1:alpha=1,bravo=1,charlie=1,delta=1"
( envargs "$d"; exec env -i "${E[@]}" gdbus call --session --dest org.kde.KWin --object-path /VirtualDesktopManager \
    --method org.freedesktop.DBus.Properties.Set org.kde.KWin.VirtualDesktopManager current "<'$cur1'>" ) > "$d/dbus-switch.txt"; settle
# Switch through KWin's own shortcut path (Ctrl+Meta+Right), the same
# VirtualDesktopManager::setCurrent path that native touchpad gestures use.
step key-switch-right "2:delta=1"
( client "$d" "$BIN/key-driver" 29 125 106 ); settle
step key-switch-left "1:alpha=1,bravo=1,charlie=1,delta=1"
( client "$d" "$BIN/key-driver" 29 125 105 ); settle
step key-switch-left-2 "0:alpha=1,charlie=1,delta=1"
( client "$d" "$BIN/key-driver" 29 125 105 ); settle
# Moves while desktop 0 is shown: B1 arrives, A1 leaves.
step move-arrives "0:alpha=1,bravo=1,charlie=1,delta=1"
place B1 0; settle
step move-leaves "0:bravo=1,charlie=1,delta=1"
place A1 2; settle
# D1 off all desktops: KWin puts it on the current desktop (0) only.
step all-off "0:bravo=1,charlie=1,delta=1"
helper alloff "UnityQt LDT D1" >> "$d/placements.jsonl"; settle
step all-off-elsewhere "1:alpha=1,charlie=1"
( client "$d" "$BIN/key-driver" 29 125 106 ); settle
step final-desktop2 "2:alpha=1"
( client "$d" "$BIN/key-driver" 29 125 106 ); settle
step end ""
state "$d/state-final.json"
touch "$d/fixture-stop"; sleep 1
kill -0 "${pids[2]}" 2>/dev/null && echo alive > "$d/shell-alive.txt" || echo dead > "$d/shell-alive.txt"
cleanup
python3 "$SRC/tools/check-launcher-desktops.py" "$OUT"
