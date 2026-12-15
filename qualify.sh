#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
root="$PWD"
mkdir -p evidence
dir="$(mktemp -d "$root/evidence/panel-XXXXXXXX")"
archive="$HOME/unityplasma-${dir##*/}.zip"
finish() {
    status=$?
    trap - EXIT
    printf '%s\n' "$status" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib, sys, zipfile
root = pathlib.Path(sys.argv[1])
with zipfile.ZipFile(sys.argv[2], "x", compression=zipfile.ZIP_DEFLATED) as z:
    for p in sorted(root.rglob("*")):
        if p.is_file():
            z.write(p, p.relative_to(root))
PY
    printf '\nEvidence: %s\n' "$archive"
    exit "$status"
}
trap finish EXIT
{
    git rev-parse HEAD
    git status --short
    uname -a
    dpkg-query -W 'qt6-base-dev' 'qt6-declarative-dev' 'plasma-workspace' 'kwin-wayland' 'fonts-ubuntu' || true
    printf 'Host session: %s\n' "${XDG_SESSION_TYPE:-unknown}"
} > "$dir/environment.txt" 2>&1
# Run both acquisition and rendering even if one fails; preserve both logs.
result=0
python3 tools/acquire-reference.py > "$dir/reference.log" 2>&1 || result=1
if bash build.sh > "$dir/build.log" 2>&1; then
    for scale in 1 1.25 1.5 1.75 2; do
        env -u QT_SCREEN_SCALE_FACTORS -u QT_DEVICE_PIXEL_RATIO \
            QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software QT_SCALE_FACTOR="$scale" \
            QT_SCALE_FACTOR_ROUNDING_POLICY=PassThrough \
            timeout 20 ./build/panel-probe "$dir/panel-$scale.png" \
            > "$dir/panel-$scale.log" 2>&1 || result=1
    done
else
    result=1
fi
exit "$result"
