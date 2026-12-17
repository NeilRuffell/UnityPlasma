#!/usr/bin/env bash
# Cloud-only: the panel's application identity resolver on the extracted 26.10
# KService, checked case by case against the real libtaskmanager 6.7.5
# (needs libtaskmanager6 and plasma-workspace-dev extracted into the sysroot).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${1:-$(git -C "$HERE" rev-parse --show-toplevel)}
SP=${UNITY_CLOUD_DIR:?}; S=$SP/sysroot; B=$SP/build-identity; R=$HERE/srun
rm -rf $B; mkdir -p $B; cd $B
Q=$S/usr/include/x86_64-linux-gnu/qt6
INC="-I$B -I$Q -I$Q/QtCore -I$Q/QtGui -I$SRC/standalone -I$S/usr/include"
for m in KService KCoreAddons KConfig KConfigCore; do INC="$INC -I$S/usr/include/KF6/$m"; done
parity=""; libs=""
if [[ -f $S/usr/include/taskmanager/tasktools.h ]]; then
    parity="-DUNITYQT_TASKMANAGER_PARITY"; libs="-ltaskmanager"
    INC="$INC -I$S/usr/include/KF6/KItemModels -I$Q/QtQml -I$Q/QtQuick"
fi
# The helper runs directly (spawned by the test), so it is built natively.
gcc -O1 -Wall -o $B/identity-process-helper $SRC/tests/identity-process-helper.c
$R $S/usr/lib/qt6/libexec/moc $INC -o moc_application-identity.cpp $SRC/standalone/application-identity.h
g++ -std=c++20 -fPIC -O1 -Wall -Wextra -DQT_CORE_LIB -DQT_GUI_LIB $parity $INC \
  $SRC/tests/application-identity-test.cpp $SRC/standalone/application-identity.cpp moc_application-identity.cpp -o application-identity-test \
  -L$S/usr/lib/x86_64-linux-gnu $libs -lKF6Service -lKF6CoreAddons -lKF6ConfigCore -lQt6Gui -lQt6Core \
  -Wl,-rpath-link,$S/usr/lib/x86_64-linux-gnu -Wl,--unresolved-symbols=ignore-in-shared-libs 2>&1 | grep -E "error|warning" | grep -v sysroot || true
env -i UNITY_CLOUD_DIR=$SP HOME=/tmp UNITYQT_IDENTITY_HELPER=$B/identity-process-helper PATH=/usr/bin:/bin QT_PLUGIN_PATH=$S/usr/lib/x86_64-linux-gnu/qt6/plugins \
  $R $B/application-identity-test 2>&1 | grep -vE "locale|UTF-8|reconfigure|manual page|for more information"
