#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p evidence
dir="$(mktemp -d "$PWD/evidence/controls-XXXXXXXX")"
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
{ git rev-parse HEAD; git status --short; dpkg-query -W plasma-workspace kwin-wayland; } > "$dir/environment.txt" 2>&1
bash build.sh > "$dir/build.log" 2>&1
UNITY_CONTROL_PROBE="$PWD/build/window-probe" bash qualify-native.sh "$dir/native" > "$dir/native-run.log" 2>&1
