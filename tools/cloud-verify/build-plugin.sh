#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${1:-$(git -C "$HERE" rev-parse --show-toplevel)}
SP=${UNITY_CLOUD_DIR:?}; S=$SP/sysroot; B=$SP/build-plugin; rm -rf $B; mkdir -p $B; cd $B
Q=$S/usr/include/x86_64-linux-gnu/qt6
INC="-I$B -I$S/usr/include/kwin -I$Q"; for m in QtCore QtGui QtDBus QtWidgets QtQuick QtQml QtQmlIntegration QtOpenGL QtNetwork; do INC="$INC -I$Q/$m"; done
for k in KConfigCore KConfig KCoreAddons KWindowSystem; do INC="$INC -I$S/usr/include/KF6/$k"; done
$HERE/srun $S/usr/lib/qt6/libexec/moc $INC -o windowdrag.moc $SRC/kwin-plugin/windowdrag.cpp
for cc in g++ clang++; do
  $cc -std=c++23 -fPIC -shared -O1 -Wall -Wextra -DQT_NO_DEBUG $INC -I$S/usr/include/libdrm -idirafter $S/usr/include $SRC/kwin-plugin/windowdrag.cpp \
    -o uqd-$cc.so -L$S/usr/lib/x86_64-linux-gnu -lkwin -lQt6DBus -lQt6Core -Wl,--no-undefined \
    -Wl,-rpath-link,$S/usr/lib/x86_64-linux-gnu -Wl,-rpath-link,$S/lib/x86_64-linux-gnu 2> $cc.log || true; echo "$cc exit $? warnings $(grep -c 'warning:' $cc.log) errors $(grep -c 'error:' $cc.log)"
  grep -E "error:|windowdrag.cpp.*warning" $cc.log | head || true
done
strings uqd-g++.so | grep -E "PluginFactoryInterface6|EnabledByDefault" | head -3
