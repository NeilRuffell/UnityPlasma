#!/usr/bin/env bash
# Cloud-only: shared top-panel icon size fixture on the extracted 26.10 Qt/Kirigami runtime.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${1:-$(git -C "$HERE" rev-parse --show-toplevel)}
SP=${UNITY_CLOUD_DIR:?}; S=$SP/sysroot; B=$SP/build-icontest; R=$HERE/srun
rm -rf $B; mkdir -p $B/ui; cd $B
Q=$S/usr/include/x86_64-linux-gnu/qt6
INC="-I$B -I$Q"; for m in QtCore QtGui QtQml QtQuick QtTest QtQmlIntegration QtQmlMeta QtQmlModels QtOpenGL QtNetwork; do INC="$INC -I$Q/$m"; done
$R $S/usr/lib/qt6/libexec/moc $INC -o panel-icon-test.moc $SRC/tests/panel-icon-test.cpp
g++ -std=c++20 -fPIC -O1 -Wall -Wextra -DQT_GUI_LIB -DQT_QUICK_LIB -DQT_QML_LIB -DQT_TESTLIB_LIB -DQT_CORE_LIB $INC -idirafter $S/usr/include $SRC/tests/panel-icon-test.cpp -o panel-icon-test \
  -L$S/usr/lib/x86_64-linux-gnu -lQt6Test -lQt6Quick -lQt6Qml -lQt6Gui -lQt6Core \
  -Wl,-rpath-link,$S/usr/lib/x86_64-linux-gnu -Wl,--unresolved-symbols=ignore-in-shared-libs 2>&1 | grep -E "error|warning" | grep -v sysroot || true
cp $SRC/containments/panel/contents/ui/{PanelSurface,WindowControls}.qml $SRC/standalone/StandalonePanel.qml ui/
for scale in ${SCALES:-1}; do
  echo "== QT_SCALE_FACTOR=$scale"
  env -i UNITY_CLOUD_DIR=$SP HOME=/tmp PATH=/usr/bin QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=$scale XDG_RUNTIME_DIR=${UNITY_CLOUD_DIR:?} XDG_DATA_DIRS=$S/usr/share UNITY_TEST_ICON_THEME=breeze \
    QT_PLUGIN_PATH=$S/usr/lib/x86_64-linux-gnu/qt6/plugins QML_IMPORT_PATH=$S/usr/lib/x86_64-linux-gnu/qt6/qml \
    QT_QUICK_BACKEND=software FONTCONFIG_FILE=/etc/fonts/fonts.conf \
    $R $B/panel-icon-test $B/ui $B/panel-icons-$scale.png 2>&1 | grep -vE "generated/|QFont|fontconfig|propagateSizeHints|offscreen" || true
done
