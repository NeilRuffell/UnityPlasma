#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$(git -C "$HERE" rev-parse --show-toplevel)
SP=${UNITY_CLOUD_DIR:?}; S=$SP/sysroot; B=$SP/build-desktop-files; R=$HERE/srun
mkdir -p "$B"; cd "$B"
Q=$S/usr/include/x86_64-linux-gnu/qt6
INC="-I$Q -I$S/usr/lib/x86_64-linux-gnu/qt6/mkspecs/linux-g++"
for d in "$Q"/Qt* "$S"/usr/include/KF6/*; do INC="$INC -I$d"; done
for header in desktop-files wallpaper-controller; do
    "$R" "$S/usr/lib/qt6/libexec/moc" $INC -o "moc_$header.cpp" "$SRC/standalone/$header.h"
done
g++ -std=c++20 -fPIC -O1 -DQT_GUI_LIB -DQT_WIDGETS_LIB -DQT_TESTLIB_LIB -DQT_CORE_LIB -Wno-deprecated-declarations $INC -idirafter "$S/usr/include" \
    "$SRC/tests/desktop-files-test.cpp" "$SRC/standalone/desktop-files.cpp" "$SRC/standalone/wallpaper-controller.cpp" moc_*.cpp \
    -o desktop-files-test -L"$S/usr/lib/x86_64-linux-gnu" -lKF6KIOFileWidgets -lKF6KIOWidgets -lKF6KIOGui -lKF6KIOCore \
    -lKF6CoreAddons -lKF6ConfigCore -lKF6GuiAddons -lKF6JobWidgets -lKF6WidgetsAddons -lQt6Quick -lQt6Qml -lQt6Widgets -lQt6Gui -lQt6Core -lQt6Test \
    -Wl,-rpath-link,"$S/usr/lib/x86_64-linux-gnu" -Wl,--unresolved-symbols=ignore-in-shared-libs
mkdir -p "$B/runtime"; chmod 700 "$B/runtime"
rc=0
if [[ ${UNITY_DESKTOP_NO_BUS:-0} == 1 ]]; then
    runner=(env DBUS_SESSION_BUS_ADDRESS="unix:path=$B/runtime/nonexistent")
else
    runner=(dbus-run-session -- env)
fi
for scale in ${SCALES:-1 1.25 1.5 1.75 2}; do
    echo "== QT_SCALE_FACTOR=$scale"
    "${runner[@]}" UNITY_DESKTOP_CAPTURE="$B/desktop-$scale.png" QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR="$scale" QT_QUICK_BACKEND=software \
      XDG_RUNTIME_DIR="$B/runtime" XDG_DATA_DIRS="$S/usr/share" QT_PLUGIN_PATH="$S/usr/lib/x86_64-linux-gnu/qt6/plugins" \
      QML_IMPORT_PATH="$S/usr/lib/x86_64-linux-gnu/qt6/qml" "$R" "$B/desktop-files-test" "$SRC/standalone/StandaloneDesktop.qml" || rc=1
done
exit "$rc"
