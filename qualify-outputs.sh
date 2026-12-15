#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p evidence build
prefix=outputs
if [[ "${UNITY_LOGIN_SHELL_GATE:-}" == 1 ]]; then prefix=login-shell; fi
if [[ "${UNITY_RELOAD_GATE:-}" == 1 ]]; then prefix=reload; fi
if [[ "${UNITY_NAMESPACE_GATE:-}" == 1 ]]; then prefix=config-namespace; fi
dir="$(mktemp -d "$PWD/evidence/$prefix-XXXXXXXX")"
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
if [[ "${UNITY_LOGIN_SHELL_GATE:-}" == 1 ]]; then
    python3 tools/test-login-layout.py > "$dir/login-layout-parser-tests.log" 2>&1
    # Read-only, narrowly scoped host startup information for the future
    # session registration. Do not dump environment variables or other config.
    {
        printf 'Stock Wayland session entries:\n'
        for entry in /usr/share/wayland-sessions/*plasma*.desktop; do
            [[ -f "$entry" ]] || continue
            printf '%s\n' "$entry"
            grep -E '^(Exec|TryExec|DesktopNames)=' "$entry" || true
        done
        printf 'startplasma-wayland: '
        command -v startplasma-wayland || true
        printf 'ShellPackage override: '
        kreadconfig6 --file plasmashellrc --group Shell --key ShellPackage || true
        printf 'Plasma shell service:\n'
        systemctl --user show plasma-plasmashell.service -p FragmentPath -p DropInPaths || true
    } > "$dir/login-host-preflight.txt" 2>&1
fi
# Retain old package if present; do not overwrite or delete unrelated paths.
if [[ -e build/launcher-package ]]; then
    mv build/launcher-package "build/launcher-package-${dir##*/}"
fi
python3 tools/stage-launcher.py "$dir/reference" "$PWD/build/launcher-package" > "$dir/reference.log" 2>&1
if [[ "${UNITY_NAMESPACE_GATE:-}" == 1 ]]; then
    cmake -S . -B build/config-namespace -DUNITY_CONFIG_NAMESPACE_TEST=ON > "$dir/namespace-build.log" 2>&1
    cmake --build build/config-namespace --target unity-config-init >> "$dir/namespace-build.log" 2>&1
    export UNITY_CONFIG_INIT_LIB="$PWD/build/config-namespace/libunity-config-init.so"
    [[ -f "$UNITY_CONFIG_INIT_LIB" ]]
fi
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
UNITY_OUTPUT_PROBE="$PWD/build/output-probe" UNITY_LAUNCHER_PACKAGE="$PWD/build/launcher-package" bash qualify-native.sh "$dir/native" > "$dir/native-run.log" 2>&1 || result=1
exit "$result"
