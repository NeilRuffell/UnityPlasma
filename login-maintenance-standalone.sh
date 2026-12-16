#!/usr/bin/env bash
# UnityQt login maintenance: session-exclusive KWin window-drag plugin.
# Builds kwin-plugin/ against the installed kwin-dev, then (sudo) installs it and
# the matching start-session below the owned UnityQt root only. Nothing is put
# in a system plugin directory and no KWin/Plasma configuration is written; only
# a UnityQt login points its own KWin at the plugin. No service is restarted:
# changes take effect at the next UnityQt login (controlled logout/login).
# Usage: login-maintenance-standalone.sh [--disable-plugin | --rollback | --status]
set -euo pipefail
cd "$(dirname "$0")"
root=/usr/local/share/unityqt-standalone
[[ $(id -u) != 0 ]] || { echo "Run as the normal user; sudo is requested for the install step." >&2; exit 1; }
op=install
if [[ $# == 1 && $1 =~ ^--(disable-plugin|rollback|status)$ ]]; then op=${1#--}
elif [[ $# != 0 ]]; then echo "Usage: login-maintenance-standalone.sh [--disable-plugin | --rollback | --status]" >&2; exit 2; fi
if [[ $op == status ]]; then exec python3 tools/login-maintenance.py status; fi
[[ -z $(git status --porcelain --untracked-files=no) ]] || { echo "Tracked source changes present." >&2; exit 1; }
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-login-maintenance-XXXXXXXX")
archive="$HOME/unityplasma-${dir##*/}.zip"
finish() {
    rc=$?
    trap - EXIT
    printf '%s\n' "$rc" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib,sys,zipfile
with zipfile.ZipFile(sys.argv[2],"x",compression=zipfile.ZIP_DEFLATED) as z:
    for p in sorted(pathlib.Path(sys.argv[1]).rglob("*")):
        if p.is_file() and not p.is_symlink(): z.write(p,p.relative_to(sys.argv[1]))
PY
    echo "Evidence: $archive"
    exit "$rc"
}
trap finish EXIT
facts() {
    {
        echo "== status"; python3 tools/login-maintenance.py status
        echo "== user manager QT_PLUGIN_PATH"; systemctl --user show-environment | grep '^QT_PLUGIN_PATH=' || echo none
        for u in plasma-kwin_wayland.service; do
            echo "== $u"; systemctl --user show "$u" -p FragmentPath -p DropInPaths -p Environment -p ActiveState -p MainPID
        done
        echo "== registration"; ls -l "$root/start-session" "$root/.unityqt-owned"; sha256sum "$root/start-session"
        echo "== stock Plasma plugin search (must not list unityqt-window-drag)"
        find /usr/lib/x86_64-linux-gnu/qt6/plugins/kwin -name '*unityqt*' 2>/dev/null || :
    } > "$dir/$1" 2>&1
}
# KWinConfig.cmake also needs libdrm, Vulkan and wayland-server development files,
# which kwin-dev 4:6.7.5-0ubuntu1 does not declare as dependencies.
deps="kwin-dev extra-cmake-modules libdrm-dev libvulkan-dev libwayland-dev"
{ git rev-parse HEAD; dpkg-query -W kwin-wayland libkwin6 $deps 2>&1 || :; } | tee "$dir/environment.txt"
facts before.txt
python3 tests/test-standalone-routing.py > "$dir/routing-tests.log" 2>&1
python3 tests/test-login-maintenance.py > "$dir/maintenance-tests.log" 2>&1
case $op in
disable-plugin) sudo python3 tools/login-maintenance.py disable-plugin | tee "$dir/result.txt" ;;
rollback) sudo python3 tools/login-maintenance.py rollback | tee "$dir/result.txt" ;;
install)
    # The superseded candidate (aa1acf5) installed into Qt's system plugin
    # directory; that copy must not exist alongside the session-exclusive one.
    legacy="$(qtpaths6 --query QT_INSTALL_PLUGINS)/kwin/plugins/unityqt-window-drag.so"
    if [[ -e "$legacy" ]]; then
        echo "Remove the superseded system-directory plugin first: sudo rm -- '$legacy'" >&2; exit 1
    fi
    kwin=$(dpkg-query -W -f='${Version}' kwin-wayland)
    for p in $deps; do
        [[ $(dpkg-query -W -f='${Status}' "$p" 2>/dev/null) == "install ok installed" ]] || { echo "Install build dependencies first: sudo apt install $deps" >&2; exit 1; }
    done
    dev=$(dpkg-query -W -f='${Version}' kwin-dev)
    [[ "$kwin" == "$dev" ]] || { echo "kwin-dev $dev does not match running kwin-wayland $kwin" >&2; exit 1; }
    build=build/kwin-window-drag
    rm -rf "$build"
    cmake -S kwin-plugin -B "$build" -DCMAKE_BUILD_TYPE=RelWithDebInfo > "$dir/configure.log" 2>&1
    cmake --build "$build" -j2 > "$dir/build.log" 2>&1
    so="$build/kwin/plugins/unityqt-window-drag.so"
    ldd "$so" > "$dir/linkage.txt"
    ! grep -q 'not found' "$dir/linkage.txt"
    sha256sum "$so" standalone/start-session | tee "$dir/candidate-sha256.txt"
    sudo python3 tools/login-maintenance.py install standalone/start-session "$so" | tee "$dir/result.txt"
    cmp "$so" "$root/kwin-plugins/kwin/plugins/unityqt-window-drag.so"
    cmp standalone/start-session "$root/start-session"
    ;;
esac
facts after.txt
echo "PASS: $op recorded. Effective at the next UnityQt login; routine shell updates are unaffected." | tee -a "$dir/result.txt"
