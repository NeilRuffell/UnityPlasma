#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p evidence build
dir="$(mktemp -d "$PWD/evidence/groups-XXXXXXXX")"
archive="$HOME/unityplasma-${dir##*/}.zip"
finish() {
    status=$?
    trap - EXIT
    printf '%s\n' "$status" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib,sys,zipfile
root=pathlib.Path(sys.argv[1])
with zipfile.ZipFile(sys.argv[2],"x",compression=zipfile.ZIP_DEFLATED) as z:
    for p in sorted(root.rglob("*")):
        if p.is_file(): z.write(p,p.relative_to(root))
PY
    printf '\nEvidence: %s\n' "$archive"
    exit "$status"
}
trap finish EXIT
{ git rev-parse HEAD; git status --short; dpkg-query -W plasma-workspace kwin-wayland qt6-declarative-dev; } > "$dir/environment.txt" 2>&1
# Retain old package if present; do not overwrite or delete unrelated paths.
if [[ -e build/launcher-package ]]; then
    mv build/launcher-package "build/launcher-package-${dir##*/}"
fi
python3 tools/stage-launcher.py "$dir/reference" "$PWD/build/launcher-package" > "$dir/reference.log" 2>&1
bash build.sh > "$dir/build.log" 2>&1
theme="$(kreadconfig6 --file kdeglobals --group Icons --key Theme --default breeze)"
assets="$PWD/build/launcher-package/contents/ui/generated"
env QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=1 ./build/launcher-art "$assets" "$theme" > "$dir/art.log" 2>&1
mkdir "$dir/generated-art"
cp "$assets"/tile-*.png "$assets"/icon-*.png "$dir/generated-art/"
sha256sum "$dir/generated-art/"*.png > "$dir/generated-art.sha256"
result=0
for scale in 1.5; do
    env -u QT_SCREEN_SCALE_FACTORS -u QT_DEVICE_PIXEL_RATIO \
        QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software QT_SCALE_FACTOR="$scale" \
        QT_SCALE_FACTOR_ROUNDING_POLICY=PassThrough \
        timeout 20 ./build/launcher-probe "$dir/launcher-$scale.png" > "$dir/launcher-$scale.log" 2>&1 || result=1
done
UNITY_PIN_PROBE="$PWD/build/window-probe" UNITY_LAUNCHER_PACKAGE="$PWD/build/launcher-package" bash qualify-native.sh "$dir/pins" > "$dir/pins-run.log" 2>&1 || result=1
UNITY_GROUP_PROBE="$PWD/build/window-probe" UNITY_LAUNCHER_PACKAGE="$PWD/build/launcher-package" bash qualify-native.sh "$dir/native" > "$dir/native-run.log" 2>&1 || result=1
exit "$result"
