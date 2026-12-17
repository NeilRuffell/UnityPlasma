#!/usr/bin/env bash
# Build and stage a standalone login candidate without registering or launching it.
set -euo pipefail
cd "$(dirname "$0")"
root="$PWD"
[[ $(id -u) != 0 && $# == 0 ]] || { echo "Run as normal user without arguments." >&2; exit 1; }
[[ -z $(git status --porcelain --untracked-files=no) ]] || { echo "Tracked source changes present." >&2; exit 1; }
mkdir -p evidence sandbox
dir=$(mktemp -d "$root/evidence/standalone-login-stage-XXXXXXXX")
stage=$(mktemp -d "$root/sandbox/standalone-login-stage-XXXXXXXX")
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
{ git rev-parse HEAD; git status --porcelain --untracked-files=no; dpkg-query -W plasma-workspace kwin-wayland; } > "$dir/environment.txt"
python3 tests/test-standalone-routing.py > "$dir/routing-tests.log" 2>&1
payload="$stage/payload"
mkdir -p "$payload"
cmake -S . -B build/standalone -DUNITY_STANDALONE_TEST=ON > "$dir/configure.log" 2>&1
cmake --build build/standalone --target unityqt-shell launcher-art -j2 > "$dir/build.log" 2>&1
install -m755 build/standalone/unityqt-shell "$payload/unityqt-shell"
ldd "$payload/unityqt-shell" > "$dir/linkage.txt"
if grep -Ei 'lib(plasma\.so|plasmaquick\.so|KF6Plasma|taskmanager)|not found' "$dir/linkage.txt"; then exit 1; fi
strings "$payload/unityqt-shell" > "$dir/strings.tmp"
if grep -E 'UNITYQT_NESTED_INPUT_BOUND|task-command.txt|dash-command.txt|session-controls-request|org_kde_kwin_fake_input' "$dir/strings.tmp" > "$dir/forbidden-symbols.txt"; then rm "$dir/strings.tmp"; exit 1; fi
rm "$dir/strings.tmp"
python3 tools/stage-panel.py "$payload/panel" > "$dir/panel-stage.log" 2>&1
python3 tools/stage-window-art.py "$payload/panel" "$dir/window-art" > "$dir/window-art-stage.log" 2>&1
python3 tools/stage-launcher.py "$stage/reference" "$payload/launcher" > "$dir/launcher-stage.log" 2>&1
theme=$(kreadconfig6 --file kdeglobals --group Icons --key Theme --default breeze)
env QT_QPA_PLATFORM=offscreen QT_SCALE_FACTOR=1 build/standalone/launcher-art "$payload/launcher/contents/ui/generated" "$theme" > "$dir/art.log" 2>&1
rm "$payload/panel/contents/ui/SessionControls.qml" "$payload/panel/contents/ui/SessionBackend.qml"
cp standalone/StandalonePanel.qml "$payload/panel/contents/ui/"
cp standalone/StandaloneLauncher.qml standalone/LauncherMediaPlayers.qml standalone/StandaloneDash.qml standalone/StandaloneDesktop.qml "$payload/launcher/contents/ui/"
install -m755 standalone/start-session "$payload/start-session"
cp standalone/login-session.desktop standalone/org.unityqt.shell.desktop "$payload/"
git rev-parse HEAD > "$payload/revision"
mkdir -p "$payload/licenses"
cp "$stage/reference/COPYING" "$stage/reference/COPYING.LGPL" "$stage/reference/debian/copyright" "$payload/licenses/"
dpkg-deb --fsys-tarfile reference/cache/light-themes_14.04+16.04.20160415-0ubuntu1_all.deb | tar -xOf - ./usr/share/doc/light-themes/copyright > "$payload/licenses/light-themes-copyright"
python3 - "$payload" "$dir" <<'PY'
import hashlib,json,pathlib,runpy,subprocess,sys
p,d=map(pathlib.Path,sys.argv[1:])
packages=("plasma-workspace","kwin-wayland","libkf6configcore6","libqt6core6t64","liblayershellqtinterface6")
versions={n:subprocess.check_output(["dpkg-query","-W","-f=${Version}",n],text=True) for n in packages}
(p/"versions.json").write_text(json.dumps(versions,indent=2)+"\n")
route=runpy.run_path(str(p/"start-session"))
assert route["ROOT"]==pathlib.Path("/usr/local/share/unityqt-standalone")
(d/"runtime-dropin.conf").write_bytes(route["DROP_BYTES"])
for name in ("login-session.desktop","org.unityqt.shell.desktop","versions.json","revision"):
    (d/name).write_bytes((p/name).read_bytes())
assert (p/"org.unityqt.shell.desktop").read_text().splitlines().count("X-KDE-Wayland-Interfaces=org_kde_plasma_window_management")==1
for f in p.rglob("*"):
    assert not f.is_symlink(), f
    assert f.is_file() or f.is_dir(), f
entries={str(f.relative_to(p)):hashlib.sha256(f.read_bytes()).hexdigest() for f in sorted(p.rglob("*")) if f.is_file()}
(d/"payload-manifest.json").write_text(json.dumps(entries,indent=2)+"\n")
print("PASS: isolated staged payload",len(entries),"files")
PY
printf '%s\n' "$payload" > "$dir/staged-path.txt"
printf 'Staged payload: %s\nStaged manifest: %s\n' "$payload" "$dir/payload-manifest.json"
printf 'Staging complete; no registration or service changes.\n'
