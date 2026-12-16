#!/usr/bin/env bash
# One-time, operator-approved host integration for UnityQt panel window drag.
# Builds kwin-plugin/ against the installed kwin-dev and installs one file into
# Qt's plugin directory as kwin/plugins/unityqt-window-drag.so. The plugin is
# disabled by default (KWin never loads it on its own, including in stock
# Plasma); the UnityQt shell loads it at runtime via org.kde.KWin.Plugins.
# It writes no KWin or Plasma configuration. Remove with: --remove
set -euo pipefail
cd "$(dirname "$0")"
[[ $(id -u) != 0 ]] || { echo "Run as the normal user; sudo is requested for the install step." >&2; exit 1; }
plugindir=$(qtpaths6 --query QT_INSTALL_PLUGINS)
[[ "$plugindir" == /usr/lib/*/qt6/plugins ]] || { echo "Unexpected Qt plugin directory: $plugindir" >&2; exit 1; }
target="$plugindir/kwin/plugins/unityqt-window-drag.so"
if [[ $# == 1 && $1 == --remove ]]; then
    if [[ -e "$target" ]]; then
        ! dpkg-query -S "$target" >/dev/null 2>&1 || { echo "Refusing: $target is package-owned" >&2; exit 1; }
        sudo rm -f -- "$target"
    fi
    echo "Removed $target (a running KWin keeps an already loaded copy until it exits)."
    exit 0
fi
[[ $# == 0 ]] || { echo "Usage: install-kwin-window-drag.sh [--remove]" >&2; exit 2; }
[[ -z $(git status --porcelain --untracked-files=no) ]] || { echo "Tracked source changes present." >&2; exit 1; }
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/kwin-window-drag-install-XXXXXXXX")
archive="$HOME/unityplasma-${dir##*/}.zip"
finish() {
    rc=$?
    trap - EXIT
    printf '%s\n' "$rc" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib,sys,zipfile
with zipfile.ZipFile(sys.argv[2],"x",compression=zipfile.ZIP_DEFLATED) as z:
    for p in sorted(pathlib.Path(sys.argv[1]).iterdir()):
        if p.is_file(): z.write(p,p.name)
PY
    echo "Evidence: $archive"
    exit "$rc"
}
trap finish EXIT
kwin=$(dpkg-query -W -f='${Version}' kwin-wayland)
dev=$(dpkg-query -W -f='${Version}' kwin-dev)
{ git rev-parse HEAD; echo "kwin-wayland $kwin"; echo "kwin-dev $dev"; echo "plugin dir $plugindir"; } | tee "$dir/environment.txt"
[[ "$kwin" == "$dev" ]] || { echo "kwin-dev does not match the running kwin-wayland package" >&2; exit 1; }
upstream=${kwin#*:}; upstream=${upstream%%-*}
build=build/kwin-window-drag
rm -rf "$build"
cmake -S kwin-plugin -B "$build" -DCMAKE_BUILD_TYPE=RelWithDebInfo > "$dir/configure.log" 2>&1
cmake --build "$build" -j2 > "$dir/build.log" 2>&1
so="$build/kwin/plugins/unityqt-window-drag.so"
# KWin's loader requires this exact interface id; verify before installing.
grep -aq "org.kde.kwin.PluginFactoryInterface$upstream" "$so" || { echo "Plugin interface does not name KWin $upstream" >&2; exit 1; }
ldd "$so" > "$dir/linkage.txt"
! grep -q 'not found' "$dir/linkage.txt"
sha256sum "$so" | tee "$dir/plugin-sha256.txt"
if [[ -e "$target" ]]; then
    ! dpkg-query -S "$target" >/dev/null 2>&1 || { echo "Refusing: $target is package-owned" >&2; exit 1; }
fi
sudo install -D -m644 -o root -g root "$so" "$target"
cmp "$so" "$target"
echo "PASS: installed $target (disabled by default; loaded only by the UnityQt shell)." | tee "$dir/result.txt"
