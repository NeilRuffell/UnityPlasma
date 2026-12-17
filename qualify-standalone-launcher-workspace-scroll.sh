#!/usr/bin/env bash
# Qualification of virtual-desktop navigation by wheel over the launcher's
# Workspaces icon. Shell-only change: no login maintenance or re-login.
#   qualify-standalone-launcher-workspace-scroll.sh
#       Automated: offscreen launcher fixture at 1, 1.25, 1.5, 1.75 and 2 scale
#       (wheel input, isolation, click/hover regressions) and the production
#       WorkspaceBackend against a nested virtual kwin_wayland on a private
#       D-Bus with fresh XDG paths (order, wrapping, grid, single desktop,
#       configuration changes). Never touches the host's desktops or kwinrc.
#   ... begin            (inside the UnityQt login, installed shell == HEAD)
#       Snapshots KWin's desktops, current desktop, rows and wrapping setting
#       and the shell's invocation before operator wheel testing.
#   ... end DIR
#       Reads the shell journal since begin: navigation markers, native switch
#       replies, failures, boundaries; checks the desktop configuration is
#       unchanged and the shell was not restarted.
# No input is injected and no setting is changed. Evidence: DIR and a ZIP in $HOME.
set -euo pipefail
cd "$(dirname "$0")"
mode=${1:-auto}
unit=plasma-plasmashell.service
vdm() { busctl --user get-property org.kde.KWin /VirtualDesktopManager org.kde.KWin.VirtualDesktopManager "$1"; }
pack() { # DIR
    python3 - "$1" "$HOME/unityplasma-${1##*/}.zip" <<'PY'
import pathlib,sys,zipfile
root=pathlib.Path(sys.argv[1])
with zipfile.ZipFile(sys.argv[2],"x",compression=zipfile.ZIP_DEFLATED) as z:
    for p in sorted(root.rglob("*")):
        if p.is_file(): z.write(p,p.relative_to(root))
PY
    echo "Evidence: $1 ($HOME/unityplasma-${1##*/}.zip)"
}
mkdir -p evidence sandbox
case $mode in
auto)
    dir=$(mktemp -d "$PWD/evidence/standalone-workspace-scroll-auto-XXXXXXXX")
    { git rev-parse HEAD; git status --porcelain --untracked-files=no
      dpkg-query -W kwin-wayland qt6-base-dev qt6-declarative-dev 2>&1 || :; } > "$dir/environment.txt"
    cmake -S . -B build/standalone -DUNITY_STANDALONE_TEST=ON > "$dir/configure.log" 2>&1
    cmake --build build/standalone --target launcher-workspace-scroll-test workspace-navigation-test -j4 > "$dir/build.log" 2>&1
    fixture=$(mktemp -d "$PWD/sandbox/workspace-scroll-fixture-XXXXXXXX")
    mkdir -p "$fixture/ui/generated"
    cp containments/launcher/contents/ui/LauncherSurface.qml standalone/StandaloneLauncher.qml standalone/LauncherMediaPlayers.qml "$fixture/ui/"
    echo 'var files = {};' > "$fixture/ui/generated/assets.js"
    printf '{"screens":[{"name":"eDP-1","x":0,"y":0,"width":1366,"height":768,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1}]}\n' > "$fixture/screens.json"
    rc=0
    for scale in 1 1.25 1.5 1.75 2; do
        d=$fixture/run-$scale; mkdir -p "$d/config" "$d/data" "$d/cache" "$d/rt"; chmod 700 "$d/rt"
        env -u DBUS_SESSION_BUS_ADDRESS -u WAYLAND_DISPLAY -u DISPLAY XDG_CONFIG_HOME="$d/config" XDG_DATA_HOME="$d/data" \
            XDG_CACHE_HOME="$d/cache" XDG_RUNTIME_DIR="$d/rt" QT_QPA_PLATFORM="offscreen:configfile=$fixture/screens.json" \
            QT_SCALE_FACTOR=$scale QT_QUICK_BACKEND=software \
            timeout 180 build/standalone/launcher-workspace-scroll-test "$fixture/ui" > "$dir/fixture-$scale.log" 2>&1 || rc=1
        echo "fixture $scale $(grep -h '^RESULT' "$dir/fixture-$scale.log" || echo 'RESULT missing')" | tee -a "$dir/summary.txt"
    done
    rm -rf "$fixture"
    tools/run-workspace-navigation-test.sh build/standalone/workspace-navigation-test "$dir/nested" || rc=1
    echo "nested-kwin $(grep -h '^RESULT' "$dir/nested/navigation.log" || echo 'RESULT missing')" | tee -a "$dir/summary.txt"
    echo "$rc" > "$dir/exit-status.txt"
    pack "$dir"
    exit "$rc"
    ;;
begin)
    [[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]] || { echo "Run inside the UnityQt session." >&2; exit 1; }
    [[ $(cat /usr/local/share/unityqt-standalone/revision) == "$(git rev-parse HEAD)" ]] || { echo "Installed shell is not this revision." >&2; exit 1; }
    dir=$(mktemp -d "$PWD/evidence/standalone-workspace-scroll-physical-XXXXXXXX")
    git rev-parse HEAD > "$dir/revision.txt"
    systemctl --user show "$unit" -p InvocationID --value > "$dir/invocation.txt"
    date '+%Y-%m-%d %H:%M:%S' > "$dir/since.txt"
    for p in count rows navigationWrappingAround desktops current; do vdm "$p" > "$dir/before-$p.txt"; done
    echo "$dir"
    ;;
end)
    dir=$(realpath "${2:?usage: end DIR}")
    inv=$(cat "$dir/invocation.txt")
    for p in count rows navigationWrappingAround desktops current; do vdm "$p" > "$dir/after-$p.txt"; done
    systemctl --user show "$unit" -p InvocationID --value > "$dir/invocation-after.txt"
    journalctl --user --no-pager -o short-iso-precise --since "$(cat "$dir/since.txt")" "_SYSTEMD_INVOCATION_ID=$inv" |
        { grep -E 'UNITYQT_WORKSPACE_' || :; } > "$dir/journal.log"
    rc=0
    report() { echo "$1" | tee -a "$dir/result.txt"; }
    cmp -s "$dir/invocation.txt" "$dir/invocation-after.txt" && report "PASS shell not restarted" || { report "FAIL shell restarted"; rc=1; }
    for p in count rows navigationWrappingAround desktops; do
        cmp -s "$dir/before-$p.txt" "$dir/after-$p.txt" && report "PASS $p unchanged" || { report "FAIL $p changed"; rc=1; }
    done
    next=$(grep -c 'NAVIGATE 1 to' "$dir/journal.log" || :); prev=$(grep -c 'NAVIGATE -1 to' "$dir/journal.log" || :)
    none=$(grep -c 'NAVIGATE -\?1 none' "$dir/journal.log" || :)
    switches=$(grep -c 'WORKSPACE_ACTION "switch"' "$dir/journal.log" || :)
    failed=$(grep -c 'WORKSPACE_ACTION_FAILED' "$dir/journal.log" || :)
    report "INFO next $next previous $prev boundary-none $none switch-replies $switches failures $failed"
    (( next>0 && prev>0 )) && report "PASS both directions navigated" || { report "FAIL missing a direction"; rc=1; }
    (( failed==0 )) && report "PASS no failed native switch" || { report "FAIL native switch failures"; rc=1; }
    # A switch reply after a navigation marker answers it (rapid detents may
    # coalesce into one reply); other replies are workspace-menu selections.
    read -r navreplies menu pending < <(awk '/NAVIGATE -?1 to/ {p=1} /WORKSPACE_ACTION "switch"/ {if (p) {n++; p=0} else m++}
        END {print n+0, m+0, p+0}' "$dir/journal.log")
    report "INFO navigation switch replies $navreplies, menu switch replies $menu"
    (( navreplies>0 && pending==0 )) && report "PASS every navigation answered by a native switch" || { report "FAIL unanswered navigation"; rc=1; }
    cmp -s "$dir/before-current.txt" "$dir/after-current.txt" && report "INFO ended on the starting desktop" || report "INFO ended on a different desktop"
    if grep -q false "$dir/before-navigationWrappingAround.txt"; then
        (( none>0 )) && report "PASS boundary without wrapping observed" || report "INFO no boundary attempt observed"
    fi
    echo "$rc" > "$dir/exit-status.txt"
    pack "$dir"
    exit "$rc"
    ;;
*) echo "usage: $0 [begin | end DIR]" >&2; exit 2 ;;
esac
