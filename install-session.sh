#!/usr/bin/env bash
set -euo pipefail
printf '%s\n' "The dedicated-account installer is retired. Same-account session integration is under qualification; see docs/same-account-session.md." >&2
exit 2
cd "$(dirname "$0")"
[[ "$(id -u)" != 0 ]] || { echo "Run as your normal development user, not root." >&2; exit 1; }
[[ $# == 0 ]] || { echo "Usage: bash install-session.sh" >&2; exit 2; }
id unityplasma-test >/dev/null 2>&1 || { echo "Create dedicated account: sudo adduser unityplasma-test" >&2; exit 1; }
[[ "$(id -un)" != unityplasma-test ]] || { echo "Build from the development account." >&2; exit 1; }
[[ -z "$(git status --porcelain --untracked-files=no)" ]] || { echo "Tracked source changes present." >&2; exit 1; }
mkdir -p evidence sandbox
dir="$(mktemp -d "$PWD/evidence/install-session-XXXXXXXX")"
stage="$(mktemp -d "$PWD/sandbox/install-session-XXXXXXXX")"
archive="$HOME/unityplasma-${dir##*/}.zip"
finish() {
    rc=$?
    trap - EXIT
    printf '%s\n' "$rc" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib,sys,zipfile
p=pathlib.Path(sys.argv[1])
with zipfile.ZipFile(sys.argv[2],"x",compression=zipfile.ZIP_DEFLATED) as z:
    for f in sorted(p.rglob("*")):
        if f.is_file() and not f.is_symlink(): z.write(f,f.relative_to(p))
PY
    printf 'Evidence: %s\n' "$archive"
    exit "$rc"
}
trap finish EXIT
{ git rev-parse HEAD; dpkg-query -W plasma-workspace kwin-wayland; } > "$dir/environment.txt"
bash build.sh > "$dir/build.log" 2>&1
payload="$stage/payload"
data="$payload/data/plasma"
mkdir -p "$data/plasmoids" "$data/shells"
python3 tools/stage-panel.py "$data/plasmoids/org.unityplasma.panel" > "$dir/panel-stage.log" 2>&1
python3 tools/stage-window-art.py "$data/plasmoids/org.unityplasma.panel" "$dir/window-art" > "$dir/window-art.log" 2>&1
python3 tools/stage-launcher.py "$stage/reference" "$data/plasmoids/org.unityplasma.launcher" > "$dir/launcher-stage.log" 2>&1
# First dedicated test account uses a Breeze artwork baseline. Runtime app
# icons remain native; dynamic generated pin artwork is not yet qualified.
env QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=1 ./build/launcher-art "$data/plasmoids/org.unityplasma.launcher/contents/ui/generated" breeze > "$dir/art.log" 2>&1
cp -a session/shell "$data/shells/org.unityplasma.desktop"
cp session/start-session "$payload/start-session"
cp session/session-check.sh "$payload/session-check.sh"
cp session/login-session.desktop "$payload/login-session.desktop"
git rev-parse HEAD > "$payload/revision"
cp "$stage/reference/asset-manifest.json" "$dir/launcher-asset-manifest.json"
mkdir -p "$payload/licenses"
cp "$stage/reference/COPYING" "$stage/reference/COPYING.LGPL" "$stage/reference/debian/copyright" "$payload/licenses/"
dpkg-deb --fsys-tarfile reference/cache/light-themes_14.04+16.04.20160415-0ubuntu1_all.deb | tar -xOf - ./usr/share/doc/light-themes/copyright > "$payload/licenses/light-themes-copyright"
# No qualification hooks, no intercepted power backend in the installed package.
cmp containments/panel/contents/ui/SessionBackend.qml "$data/plasmoids/org.unityplasma.panel/contents/ui/SessionBackend.qml"
printf 'Installing experimental session for unityplasma-test only. The normal Plasma and AirClassic startup files will not be changed.\n'
sudo python3 tools/register-session.py install "$payload" > >(tee "$dir/registration.log") 2>&1
