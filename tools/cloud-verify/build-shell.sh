#!/usr/bin/env bash
# Cloud-only compile+link verification of unityqt-shell and unityqt-shell-probe
# against extracted Kubuntu 26.10 (stonking) development packages.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${1:-$(git -C "$HERE" rev-parse --show-toplevel)}
SP=${UNITY_CLOUD_DIR:?}
S=$SP/sysroot; B=$SP/build-shell; rm -rf $B; mkdir -p $B; cd $B
R=$HERE/srun
Q=$S/usr/include/x86_64-linux-gnu/qt6
P=$S/usr/share/plasma-wayland-protocols
$R $S/usr/bin/wayland-scanner client-header $P/plasma-window-management.xml unity-window-protocol.h 2>/dev/null
$R $S/usr/bin/wayland-scanner private-code $P/plasma-window-management.xml unity-window-protocol.c 2>/dev/null
$R $S/usr/bin/wayland-scanner client-header $P/plasma-virtual-desktop.xml unity-desktop-protocol.h 2>/dev/null
$R $S/usr/bin/wayland-scanner private-code $P/plasma-virtual-desktop.xml unity-desktop-protocol.c 2>/dev/null
$R $S/usr/bin/wayland-scanner client-header $P/fake-input.xml unity-fake-input.h 2>/dev/null
$R $S/usr/bin/wayland-scanner private-code $P/fake-input.xml unity-fake-input.c 2>/dev/null
INC="-I$S/usr/lib/x86_64-linux-gnu/qt6/mkspecs/linux-g++ -I$B -I$SRC/standalone -I$SRC/tests -I$Q"
for m in QtCore QtGui QtDBus QtWidgets QtQuick QtQml QtQmlIntegration QtQmlMeta QtQmlModels QtOpenGL QtNetwork QtWaylandClient QtXml; do INC="$INC -I$Q/$m"; done
for k in KConfig KConfigCore KCoreAddons KService KIO KIOCore KIOGui KIOWidgets KIOFileWidgets KJobWidgets KGuiAddons KWidgetsAddons KXmlGui KConfigWidgets KIconThemes KCompletion KItemViews KBookmarks KGlobalAccel KWindowSystem Solid KF6PulseAudioQt; do INC="$INC -I$S/usr/include/KF6/$k"; done
INC="$INC -I$S/usr/include/KF6/Solid/solid -I$S/usr/include/PlasmaActivities -I$S/usr/include/PlasmaActivitiesStats"
MOCINC="$INC -I$S/usr/include"
INC="$INC -idirafter $S/usr/include"
for h in $SRC/standalone/*.h; do grep -q Q_OBJECT $h && $R $S/usr/lib/qt6/libexec/moc $MOCINC -o moc_$(basename ${h%.h}).cpp $h; done
CXX="g++ -std=c++20 -fPIC -O1 -Wall -Wextra -Wno-deprecated-declarations -DQT_NO_DEBUG -DUNITYQT_HAVE_WINDOW_EFFECTS -DUNITYQT_HAVE_ACTIVITY_STATS -DUNITYQT_HAVE_PULSEAUDIO_QT $INC"
srcs="shell-probe.cpp native-menu.cpp window-backend.cpp application-catalog.cpp application-identity.cpp menu-backend.cpp tray-backend.cpp indicator-backend.cpp workspace-backend.cpp wallpaper-controller.cpp desktop-files.cpp unity-popup.cpp launcher-popups.cpp application-actions.cpp activity-session.cpp"
LIBS="-L$S/usr/lib/x86_64-linux-gnu -lPlasmaActivitiesStats -lPlasmaActivities -lKF6PulseAudioQt -lLayerShellQtInterface -lKF6Service -lKF6KIOGui -lKF6KIOWidgets -lKF6KIOFileWidgets -lKF6JobWidgets -lKF6GuiAddons -lKF6KIOCore -lKF6ConfigCore -lKF6CoreAddons -lKF6GlobalAccel -lKF6WindowSystem -lQt6Quick -lQt6Qml -lQt6Widgets -lQt6Gui -lQt6DBus -lQt6Core -lwayland-client -Wl,-rpath-link,$S/usr/lib/x86_64-linux-gnu -Wl,-rpath-link,$S/lib/x86_64-linux-gnu -Wl,--unresolved-symbols=ignore-in-shared-libs"
build() { # name defines extra-sources
    local name=$1 defs=$2 extra=$3 objs=""
    mkdir -p $name
    for f in $srcs $extra; do
        local src=$SRC/standalone/$f; [[ -f $src ]] || src=$B/$f
        $CXX $defs -c $src -o $name/${f%.*}.o 2> $name/${f%.*}.log || { cat $name/${f%.*}.log | grep -E "error" | head -20; return 1; }
        grep -E "warning" $name/${f%.*}.log | grep -v "/sysroot/" | head -5 || true
        objs="$objs $name/${f%.*}.o"
    done
    for m in moc_*.cpp; do [[ $name == probe && $m == moc_shell-actions.cpp ]] && continue; $CXX $defs -c $m -o $name/${m%.cpp}.o; objs="$objs $name/${m%.cpp}.o"; done
    gcc -fPIC -c unity-window-protocol.c -o $name/proto.o -idirafter $S/usr/include; objs="$objs $name/proto.o"
    gcc -fPIC -c unity-desktop-protocol.c -o $name/desktop-proto.o -idirafter $S/usr/include; objs="$objs $name/desktop-proto.o"
    [[ $name == probe ]] && { gcc -fPIC -c unity-fake-input.c -o $name/fake.o -idirafter $S/usr/include; objs="$objs $name/fake.o"; }
    g++ -o $name/$name $objs $LIBS
    echo "LINKED $name/$name $(stat -c %s $name/$name) bytes"
}
build release "-DUNITYQT_RELEASE_RUNTIME -DUNITYQT_HAVE_GLOBAL_ACCEL" "shell-actions.cpp"
build probe "" ""
