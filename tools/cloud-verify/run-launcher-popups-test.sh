#!/usr/bin/env bash
# Cloud-only offscreen qualification of the launcher tooltip/quicklist popups
# against the extracted Kubuntu 26.10 Qt/KF6 runtime: geometry and procedural
# chrome, quicklist content, desktop actions executed through KIO, persistent
# pins, LauncherEntry/D-BusMenu exporter lifecycle on a private dbus-daemon,
# and the real launcher QML with the real popup host, at 1, 1.25, 1.5, 1.75
# and 2 scale. Fresh XDG paths; the only program launched is the fixture
# action's own `sh -c 'echo ... > marker'`.
# Usage: run-launcher-popups-test.sh [SRC] ; evidence in $UNITY_CLOUD_DIR/launcher-popups-test
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${1:-$(git -C "$HERE" rev-parse --show-toplevel)}
SP=${UNITY_CLOUD_DIR:?}; S=$SP/sysroot; B=$SP/build-launcher-popups; R=$HERE/srun
OUT=$SP/launcher-popups-test
rm -rf "$B" "$OUT"; mkdir -p "$B/ui/generated" "$OUT"; cd "$B"
Q=$S/usr/include/x86_64-linux-gnu/qt6
INC="-I$B -I$SRC/standalone -I$Q -I$S/usr/lib/x86_64-linux-gnu/qt6/mkspecs/linux-g++"
for m in QtCore QtGui QtDBus QtWidgets QtQml QtQuick QtTest QtQmlIntegration QtQmlMeta QtQmlModels QtOpenGL QtNetwork QtXml; do INC="$INC -I$Q/$m"; done
INC="$INC -I$Q/QtGui/6.11.2 -I$Q/QtGui/6.11.2/QtGui"
for k in KConfig KConfigCore KCoreAddons KService KIO KIOCore KIOGui KIOFileWidgets KIOWidgets KJobWidgets KWindowSystem KBookmarks KCompletion KWidgetsAddons Solid; do INC="$INC -I$S/usr/include/KF6/$k"; done
MOC="$R $S/usr/lib/qt6/libexec/moc $INC -I$S/usr/include"
CXX="g++ -std=c++20 -fPIC -O1 -Wall -Wextra -Wno-deprecated-declarations -DQT_NO_DEBUG -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_TESTLIB_LIB -DUNITYQT_HAVE_WINDOW_EFFECTS $INC -idirafter $S/usr/include"
$MOC -o launcher-popups-test.moc "$SRC/tests/launcher-popups-test.cpp"
objs=()
for f in unity-popup launcher-popups application-catalog; do
  $MOC -o moc_$f.cpp "$SRC/standalone/$f.h"
  $CXX -c moc_$f.cpp -o moc_$f.o & $CXX -c "$SRC/standalone/$f.cpp" -o $f.o & wait
  objs+=(moc_$f.o $f.o)
done
$CXX -I$S/usr/include/KF6/Solid/solid -c "$SRC/standalone/application-actions.cpp" -o application-actions.o
objs+=(application-actions.o)
$CXX -c "$SRC/tests/launcher-popups-test.cpp" -o launcher-popups-test.o
g++ -o launcher-popups-test launcher-popups-test.o "${objs[@]}" -L$S/usr/lib/x86_64-linux-gnu \
  -lKF6Service -lKF6KIOGui -lKF6KIOFileWidgets -lKF6KIOCore -lKF6ConfigCore -lKF6CoreAddons -lKF6WindowSystem \
  -lQt6Test -lQt6Quick -lQt6Qml -lQt6Widgets -lQt6Gui -lQt6DBus -lQt6Core \
  -Wl,-rpath-link,$S/usr/lib/x86_64-linux-gnu -Wl,-rpath-link,$S/lib/x86_64-linux-gnu -Wl,--unresolved-symbols=ignore-in-shared-libs
cp "$SRC/containments/launcher/contents/ui/LauncherSurface.qml" "$SRC/standalone/StandaloneLauncher.qml" "$SRC/standalone/LauncherMediaPlayers.qml" ui/
echo 'var files = {};' > ui/generated/assets.js
FIXTURE=org.unityqt.popupfixture.desktop
rc=0
for scale in ${SCALES:-1 1.25 1.5 1.75 2}; do
  d=$B/run-$scale; mkdir -p "$d/home/.config" "$d/data/applications" "$d/cache" "$d/rt"; chmod 700 "$d/rt"
  marker=$d/action-marker
  echo '{"screens":[{"name":"eDP-1","x":0,"y":0,"width":1366,"height":768,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1}]}' > "$d/screens.json"
  sed "s|@MARKER@|$marker|g" "$SRC/tests/fixtures/$FIXTURE.in" > "$d/data/applications/$FIXTURE"
  printf '<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN" "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">\n<busconfig><type>session</type><listen>unix:path=%s</listen><auth>EXTERNAL</auth><policy context="default"><allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/><allow own="*"/></policy></busconfig>\n' "$d/rt/bus" > "$d/bus.conf"
  E=(UNITY_CLOUD_DIR=$SP HOME=$d/home XDG_CONFIG_HOME=$d/home/.config XDG_DATA_HOME=$d/data XDG_CACHE_HOME=$d/cache
     XDG_RUNTIME_DIR=$d/rt XDG_DATA_DIRS=$S/usr/share XDG_CONFIG_DIRS=$S/etc/xdg PATH=/usr/bin:/bin
     DBUS_SESSION_BUS_ADDRESS=unix:path=$d/rt/bus LANG=C.UTF-8 FONTCONFIG_FILE=/etc/fonts/fonts.conf
     QT_QPA_PLATFORM=offscreen:configfile=$d/screens.json QT_SCALE_FACTOR=$scale QT_QUICK_BACKEND=software QT_LOGGING_RULES=unityqt.popups.debug=true
     QT_PLUGIN_PATH=$S/usr/lib/x86_64-linux-gnu/qt6/plugins QML_IMPORT_PATH=$S/usr/lib/x86_64-linux-gnu/qt6/qml)
  env -i "${E[@]}" $R $S/usr/bin/dbus-daemon --config-file="$d/bus.conf" --nofork > "$d/dbus.log" 2>&1 & dbus=$!
  for _ in $(seq 40); do [[ -S $d/rt/bus ]] && break; sleep .1; done
  echo "== QT_SCALE_FACTOR=$scale"
  out=$(env -i "${E[@]}" timeout 120 $R $B/launcher-popups-test "$B/ui" "$OUT/scale-$scale" "$FIXTURE" "$marker" 2>"$OUT/scale-$scale.stderr" || true)
  kill $dbus 2>/dev/null || :; wait $dbus 2>/dev/null || :
  echo "$out" | tee "$OUT/scale-$scale.txt"
  grep -q "^RESULT PASS" <<<"$out" || rc=1
done
# Indicator and tray hover tooltips are removed, not hidden.
if grep -nE "ToolTip|tooltipTitle|tooltipText" "$SRC/standalone/StandalonePanel.qml" "$SRC/standalone/indicator-backend.cpp" "$SRC/standalone/tray-backend.cpp"; then
  echo "FAIL indicator-tooltips-removed"; rc=1
else echo "PASS indicator-tooltips-removed"; fi
# No raster popup artwork: the popup sources reference no image files.
if grep -nE '\.(png|svg|jpg)' "$SRC/standalone/unity-popup.cpp" "$SRC/standalone/launcher-popups.cpp"; then
  echo "FAIL popups-procedural-only"; rc=1
else echo "PASS popups-procedural-only"; fi
echo "OVERALL $([[ $rc == 0 ]] && echo PASS || echo FAIL)" | tee "$OUT/overall.txt"
exit $rc
