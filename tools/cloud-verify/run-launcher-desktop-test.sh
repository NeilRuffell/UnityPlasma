#!/usr/bin/env bash
# Cloud-only offscreen fixture for launcher virtual-desktop isolation, against the
# extracted Kubuntu 26.10 Qt runtime. Runs the real QML at each scale, then runs
# mutated copies of StandaloneLauncher.qml that must each FAIL.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${1:-$(git -C "$HERE" rev-parse --show-toplevel)}
SP=${UNITY_CLOUD_DIR:?}; S=$SP/sysroot; B=$SP/build-launcher-desktop; R=$HERE/srun
rm -rf $B; mkdir -p $B/ui/generated; cd $B
Q=$S/usr/include/x86_64-linux-gnu/qt6
INC="-I$B -I$Q"; for m in QtCore QtGui QtQml QtQuick QtTest QtQmlIntegration QtQmlMeta QtQmlModels QtOpenGL QtNetwork; do INC="$INC -I$Q/$m"; done
$R $S/usr/lib/qt6/libexec/moc $INC -o launcher-desktop-test.moc $SRC/tests/launcher-desktop-test.cpp
g++ -std=c++20 -fPIC -O1 -Wall -Wextra -DQT_GUI_LIB -DQT_QUICK_LIB -DQT_QML_LIB -DQT_TESTLIB_LIB -DQT_CORE_LIB $INC -idirafter $S/usr/include \
  $SRC/tests/launcher-desktop-test.cpp -o launcher-desktop-test \
  -L$S/usr/lib/x86_64-linux-gnu -lQt6Test -lQt6Quick -lQt6Qml -lQt6Gui -lQt6Core \
  -Wl,-rpath-link,$S/usr/lib/x86_64-linux-gnu -Wl,--unresolved-symbols=ignore-in-shared-libs 2>&1 | grep -E "error|warning" | grep -v sysroot || true
cp $SRC/containments/launcher/contents/ui/LauncherSurface.qml $SRC/standalone/StandaloneLauncher.qml $SRC/standalone/LauncherMediaPlayers.qml ui/
# No launcher art in the cloud stage: an empty asset table (tiles show no images).
echo 'var files = {};' > ui/generated/assets.js
# Named output (as KWin names wl_outputs) so the per-output desktop path is exercised.
echo '{"screens":[{"name":"eDP-1","x":0,"y":0,"width":1366,"height":768,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1}]}' > screens.json
run() { # UI_DIR SCALE
  env -i UNITY_CLOUD_DIR=$SP HOME=/tmp PATH=/usr/bin QT_QPA_PLATFORM=offscreen:configfile=$B/screens.json QT_SCALE_FACTOR=$2 XDG_RUNTIME_DIR=$SP \
    QT_PLUGIN_PATH=$S/usr/lib/x86_64-linux-gnu/qt6/plugins QML_IMPORT_PATH=$S/usr/lib/x86_64-linux-gnu/qt6/qml \
    QT_QUICK_BACKEND=software FONTCONFIG_FILE=/etc/fonts/fonts.conf \
    $R $B/launcher-desktop-test $1 2>&1 | grep -E "^(PASS|FAIL|INFO|RESULT)|QML failed" || true
}
rc=0
for scale in ${SCALES:-1 1.25 1.5 1.75 2}; do
  echo "== QT_SCALE_FACTOR=$scale"
  out=$(run $B/ui $scale); echo "$out"
  grep -q "^RESULT PASS" <<<"$out" || rc=1
done
# Mutations: each removes one part of the rule and must be detected.
mutate() { # NAME PYTHON-REPLACEMENT(old,new)
  local d=$B/mut-$1; mkdir -p $d/generated; cp $B/ui/LauncherSurface.qml $d/; cp $B/ui/generated/assets.js $d/generated/
  python3 -I - "$B/ui/StandaloneLauncher.qml" "$d/StandaloneLauncher.qml" "$2" "$3" <<'PY'
import sys
s=open(sys.argv[1]).read(); old,new=sys.argv[3],sys.argv[4]
assert s.count(old)==1,old
open(sys.argv[2],"w").write(s.replace(old,new))
PY
  out=$(run $d 1)
  if grep -q "^RESULT FAIL" <<<"$out"; then echo "MUTATION $1 DETECTED ($(grep -c '^FAIL' <<<"$out") failing checks)"
  else echo "MUTATION $1 NOT DETECTED"; rc=1; fi
}
mutate no-filter 'if (!onCurrentDesktop(row)) continue' ''
mutate ignore-all-desktops 'row.onAllDesktops || desktops.length===0 ||' ''
mutate ignore-output '(name && outputs[name]) || ' ''
mutate ignore-active-fallback ' || unityWindowBackend.activeDesktop' ''
mutate filter-when-unknown '!currentDesktop || ' ''
echo "OVERALL $([[ $rc == 0 ]] && echo PASS || echo FAIL)"
exit $rc
