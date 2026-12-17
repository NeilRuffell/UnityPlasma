#!/usr/bin/env bash
# Cloud-only offscreen fixture for animated launcher pin reordering, against the
# extracted Kubuntu 26.10 Qt/Kirigami runtime. Runs the real launcher QML at
# each scale, then mutated copies of LauncherSurface.qml that must each FAIL.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${1:-$(git -C "$HERE" rev-parse --show-toplevel)}
SP=${UNITY_CLOUD_DIR:?}; S=$SP/sysroot; B=$SP/build-launcher-reorder; R=$HERE/srun
rm -rf $B; mkdir -p $B/ui/generated; cd $B
Q=$S/usr/include/x86_64-linux-gnu/qt6
INC="-I$B -I$Q"; for m in QtCore QtGui QtQml QtQuick QtTest QtQmlIntegration QtQmlMeta QtQmlModels QtOpenGL QtNetwork; do INC="$INC -I$Q/$m"; done
$R $S/usr/lib/qt6/libexec/moc $INC -o moc_launcher-reorder-mocks.cpp $SRC/tests/launcher-reorder-mocks.h
g++ -std=c++20 -fPIC -O1 -Wall -Wextra -DQT_GUI_LIB -DQT_QUICK_LIB -DQT_QML_LIB -DQT_TESTLIB_LIB -DQT_CORE_LIB $INC -I$SRC/tests -idirafter $S/usr/include \
  $SRC/tests/launcher-reorder-test.cpp moc_launcher-reorder-mocks.cpp -o launcher-reorder-test \
  -L$S/usr/lib/x86_64-linux-gnu -lQt6Test -lQt6Quick -lQt6Qml -lQt6Gui -lQt6Core \
  -Wl,-rpath-link,$S/usr/lib/x86_64-linux-gnu -Wl,--unresolved-symbols=ignore-in-shared-libs 2>&1 | grep -E "error|warning" | grep -v sysroot || true
cp $SRC/containments/launcher/contents/ui/LauncherSurface.qml $SRC/standalone/StandaloneLauncher.qml $SRC/standalone/LauncherMediaPlayers.qml ui/
echo 'var files = {};' > ui/generated/assets.js
echo '{"screens":[{"name":"eDP-1","x":0,"y":0,"width":1366,"height":768,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1}]}' > screens.json
run() { # UI_DIR SCALE
  env -i UNITY_CLOUD_DIR=$SP HOME=/tmp PATH=/usr/bin QT_QPA_PLATFORM=offscreen:configfile=$B/screens.json QT_SCALE_FACTOR=$2 XDG_RUNTIME_DIR=$SP \
    QT_PLUGIN_PATH=$S/usr/lib/x86_64-linux-gnu/qt6/plugins QML_IMPORT_PATH=$S/usr/lib/x86_64-linux-gnu/qt6/qml \
    QT_QUICK_BACKEND=software FONTCONFIG_FILE=/etc/fonts/fonts.conf \
    timeout 120 $R $B/launcher-reorder-test $1 2>$B/stderr-$(basename $1)-$2.log | grep -E "^(PASS|FAIL|INFO|RESULT)|QML failed" || true
}
rc=0
for scale in ${SCALES:-1 1.25 1.5 1.75 2}; do
  echo "== QT_SCALE_FACTOR=$scale"
  out=$(run $B/ui $scale); echo "$out"
  grep -q "^RESULT PASS" <<<"$out" || rc=1
done
mutate() { # NAME OLD NEW: one rule removed from LauncherSurface.qml; must be detected
  local d=$B/mut-$1; mkdir -p $d/generated; cp $B/ui/StandaloneLauncher.qml $d/; cp $B/ui/generated/assets.js $d/generated/
  python3 -I - "$B/ui/LauncherSurface.qml" "$d/LauncherSurface.qml" "$2" "$3" <<'PY'
import sys
s=open(sys.argv[1]).read(); old,new=sys.argv[3],sys.argv[4]
assert s.count(old)==1,old
open(sys.argv[2],"w").write(s.replace(old,new))
PY
  out=$(run $d 1)
  if grep -q "^RESULT FAIL" <<<"$out"; then echo "MUTATION $1 DETECTED ($(grep -c '^FAIL' <<<"$out") failing checks)"
  else echo "MUTATION $1 NOT DETECTED"; rc=1; fi
}
mutate no-animation 'enabled: root.reorderAnimated; NumberAnimation { id: shiftAnimation;' 'enabled: false; NumberAnimation { id: shiftAnimation;'
mutate animated-coordinates 'function firstSlotCenter() { return launcherColumn.mapToItem(root,0,tileSize/2).y }' 'function firstSlotCenter() { const t=customRepeater.itemAt(0); return t ? t.mapToItem(root,0,t.height/2).y : 0 }'
mutate no-gap-close 'readonly property real liveOffset: dragSource>=0 && !dragInside ? -pitch : 0' 'readonly property real liveOffset: 0'
mutate unity-deadzone 'readonly property int dragDeadzone: 15' 'readonly property int dragDeadzone: 3'
mutate wrong-duration 'readonly property int reorderDuration: 200' 'readonly property int reorderDuration: 300'
mutate animation-never-stops 'readonly property bool animating: shiftAnimation.running' 'readonly property bool animating: true || shiftAnimation.running'
mutate drop-ignores-hidden-pins 'return target<rows.length ? ids.indexOf(rows[target].identity)' 'return target<rows.length ? target'
mutate scroll-timer-always 'running: root.scrollEdge' 'running: root.draggedPin!==""'
echo "OVERALL $([[ $rc == 0 ]] && echo PASS || echo FAIL)"
exit $rc
