#!/usr/bin/env bash
# Cloud-only offscreen qualification of the generic Plasma application actions
# in launcher quicklists (tests/application-actions-test.cpp) against the
# extracted Kubuntu 26.10 runtime, at 1, 1.25, 1.5, 1.75 and 2 scale.
# Per scale: fresh XDG paths, a private dbus-daemon, the real kactivitymanagerd
# on that bus, a private PulseAudio server with a null sink and one pacat
# playback stream. Programs launched: the fixtures' own `sh -c 'echo … > marker'`.
# Needs, beyond the README sysroot: libplasmaactivitiesstats-dev
# libplasmaactivities-dev kactivitymanagerd libqt6sql6-sqlite libkf6pulseaudioqt-dev
# pulseaudio pulseaudio-utils, plus the org/kde/plasma/private/mpris QML directory
# of plasma-workspace (dpkg-deb -x, copy only that directory).
# Usage: run-application-actions-test.sh [SRC] ; evidence in $UNITY_CLOUD_DIR/application-actions-test
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${1:-$(git -C "$HERE" rev-parse --show-toplevel)}
SP=${UNITY_CLOUD_DIR:?}; S=$SP/sysroot; B=$SP/build-application-actions; R=$HERE/srun
OUT=$SP/application-actions-test
L=$S/usr/lib/x86_64-linux-gnu
rm -rf "$B" "$OUT"; mkdir -p "$B/ui" "$OUT"; cd "$B"
Q=$S/usr/include/x86_64-linux-gnu/qt6
INC="-I$B -I$SRC/standalone -I$Q -I$L/qt6/mkspecs/linux-g++"
for m in QtCore QtGui QtDBus QtWidgets QtQml QtQuick QtTest QtQmlIntegration QtQmlMeta QtQmlModels QtOpenGL QtNetwork QtXml; do INC="$INC -I$Q/$m"; done
INC="$INC -I$Q/QtGui/6.11.2 -I$Q/QtGui/6.11.2/QtGui -I$S/usr/include/PlasmaActivities -I$S/usr/include/PlasmaActivitiesStats -I$S/usr/include/KF6/Solid/solid -I$S/usr/include/KF6/KF6PulseAudioQt"
for k in KConfig KConfigCore KCoreAddons KService KIO KIOCore KIOGui KIOFileWidgets KIOWidgets KJobWidgets KWindowSystem KBookmarks KCompletion KWidgetsAddons Solid; do INC="$INC -I$S/usr/include/KF6/$k"; done
MOC="$R $S/usr/lib/qt6/libexec/moc $INC -I$S/usr/include"
CXX="g++ -std=c++20 -fPIC -O1 -Wall -Wextra -Wno-deprecated-declarations -DQT_NO_DEBUG -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_TESTLIB_LIB -DUNITYQT_HAVE_WINDOW_EFFECTS -DUNITYQT_HAVE_ACTIVITY_STATS -DUNITYQT_HAVE_PULSEAUDIO_QT $INC -idirafter $S/usr/include"
$MOC -o application-actions-test.moc "$SRC/tests/application-actions-test.cpp"
objs=()
for f in unity-popup launcher-popups application-catalog activity-session; do
  $MOC -o moc_$f.cpp "$SRC/standalone/$f.h"
  $CXX -c moc_$f.cpp -o moc_$f.o & $CXX -c "$SRC/standalone/$f.cpp" -o $f.o & wait
  objs+=(moc_$f.o $f.o)
done
$CXX -c "$SRC/standalone/application-actions.cpp" -o application-actions.o
$CXX -c "$SRC/tests/application-actions-test.cpp" -o application-actions-test.o
g++ -o application-actions-test application-actions-test.o application-actions.o "${objs[@]}" -L$L \
  -lPlasmaActivitiesStats -lPlasmaActivities -lKF6PulseAudioQt -lKF6Service -lKF6KIOGui -lKF6KIOFileWidgets -lKF6KIOCore -lKF6ConfigCore -lKF6CoreAddons -lKF6WindowSystem \
  -lQt6Test -lQt6Quick -lQt6Qml -lQt6Widgets -lQt6Gui -lQt6DBus -lQt6Core \
  -Wl,-rpath-link,$L -Wl,-rpath-link,$S/lib/x86_64-linux-gnu -Wl,--unresolved-symbols=ignore-in-shared-libs
cp "$SRC/standalone/LauncherMediaPlayers.qml" ui/
# KSycoca's MIME offers need the generated shared-mime-info database, which
# dpkg-deb -x does not produce (update-mime-database is a package trigger).
[[ -f $S/usr/share/mime/types ]] || $R $S/usr/bin/update-mime-database "$S/usr/share/mime"
rc=0
for scale in ${SCALES:-1 1.25 1.5 1.75 2}; do
  d=$B/run-$scale; mkdir -p "$d/home/.config" "$d/data/applications" "$d/cache" "$d/rt" "$d/out"; chmod 700 "$d/rt"
  marker=$d/marker
  echo '{"screens":[{"name":"eDP-1","x":0,"y":0,"width":1366,"height":768,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1}]}' > "$d/screens.json"
  for f in "$SRC"/tests/fixtures/application-actions/*.desktop.in; do
    n=$(basename "$f" .in); sed "s|@MARKER@|$marker|g" "$f" > "$d/data/applications/$n"
  done
  # Activity-manager limbo: one activity, and a saved last-used id that is not
  # one of them (both generated, never fixed UUIDs).
  activity=$(cat /proc/sys/kernel/random/uuid); stale=$(cat /proc/sys/kernel/random/uuid)
  mkdir -p "$d/home/.local/state"
  printf '[activities]\n%s=Fixture Activity\n' "$activity" > "$d/home/.config/kactivitymanagerdrc"
  printf '[main]\ncurrentActivity=%s\n' "$stale" > "$d/home/.local/state/kactivitymanagerdstaterc"
  printf '<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN" "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">\n<busconfig><type>session</type><listen>unix:path=%s</listen><auth>EXTERNAL</auth><policy context="default"><allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/><allow own="*"/></policy></busconfig>\n' "$d/rt/bus" > "$d/bus.conf"
  E=(UNITY_CLOUD_DIR=$SP HOME=$d/home XDG_CONFIG_HOME=$d/home/.config XDG_DATA_HOME=$d/data XDG_CACHE_HOME=$d/cache
     XDG_RUNTIME_DIR=$d/rt XDG_DATA_DIRS=$S/usr/share XDG_CONFIG_DIRS=$S/etc/xdg PATH=$S/usr/bin:/usr/bin:/bin
     DBUS_SESSION_BUS_ADDRESS=unix:path=$d/rt/bus LANG=C.UTF-8 FONTCONFIG_FILE=/etc/fonts/fonts.conf
     PULSE_RUNTIME_PATH=$d/rt/pulse PULSE_SERVER=unix:$d/rt/pulse/native PULSE_STATE_PATH=$d/home/pulse
     QT_QPA_PLATFORM=offscreen:configfile=$d/screens.json QT_SCALE_FACTOR=$scale QT_QUICK_BACKEND=software
     QT_PLUGIN_PATH=$L/qt6/plugins QML_IMPORT_PATH=$L/qt6/qml "UNITYQT_PACTL=$R $S/usr/bin/pactl" "UNITYQT_SELF=$R $B/application-actions-test" UNITYQT_FIXTURE_ACTIVITY=$activity)
  env -i "${E[@]}" $R $S/usr/bin/dbus-daemon --config-file="$d/bus.conf" --nofork > "$d/dbus.log" 2>&1 & dbus=$!
  for _ in $(seq 40); do [[ -S $d/rt/bus ]] && break; sleep .1; done
  env -i "${E[@]}" $R $L/libexec/kactivitymanagerd > "$d/kamd.log" 2>&1 & kamd=$!
  env -i "${E[@]}" $R $S/usr/bin/pulseaudio -n --daemonize=no --exit-idle-time=-1 --disable-shm=yes --use-pid-file=no \
      --system=no --dl-search-path=$(echo $S/usr/lib/pulse-*/modules) --load="module-native-protocol-unix" \
      --load="module-null-sink sink_name=fixture" > "$d/pulse.log" 2>&1 & pulse=$!
  for _ in $(seq 50); do [[ -S $d/rt/pulse/native ]] && break; sleep .1; done
  env -i "${E[@]}" $R $S/usr/bin/pacat --playback --device=fixture /dev/zero > "$d/pacat.log" 2>&1 & pacat=$!
  sleep 1
  echo "== QT_SCALE_FACTOR=$scale"
  out=$(env -i "${E[@]}" timeout 180 $R $B/application-actions-test "$B/ui" "$d/out" "$marker" "$pacat" 2>"$OUT/scale-$scale.stderr" || true)
  kill $pacat $pulse $kamd $dbus 2>/dev/null || :; wait $pacat $pulse $kamd $dbus 2>/dev/null || :
  echo "$out" | tee "$OUT/scale-$scale.txt"
  grep -q "^RESULT PASS" <<<"$out" || rc=1
done
# No application identity rules: the new providers name no application.
if grep -nEi 'dolphin|konsole|firefox|chrom|systemsettings|vlc|spotify|elisa' \
    "$SRC/standalone/application-actions.cpp" "$SRC/standalone/application-actions.h" \
    "$SRC/standalone/LauncherMediaPlayers.qml"; then
  echo "FAIL no-application-specific-rules"; rc=1
else echo "PASS no-application-specific-rules"; fi
echo "OVERALL $([[ $rc == 0 ]] && echo PASS || echo FAIL)" | tee "$OUT/overall.txt"
exit $rc
