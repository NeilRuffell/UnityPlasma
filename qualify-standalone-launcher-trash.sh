#!/usr/bin/env bash
# Qualification of the launcher Trash state and quicklist (Unity 7.4.5
# TrashLauncherIcon on KIO). Shell-only change: no login maintenance or re-login.
#
#   bash qualify-standalone-launcher-trash.sh          automated: isolated KIO
#        backend test, then the launcher fixtures at 1, 1.25, 1.5, 1.75 and 2 DPR
#        (Trash section plus popups, reorder, desktop-isolation and workspace
#        scroll regressions). Runs anywhere; no installation.
#   bash qualify-standalone-launcher-trash.sh --live   read-only check of the
#        running UnityQt shell after update-standalone.sh: installed revision and
#        the shell's own Trash journal markers.
#
# The backend test is DESTRUCTIVE only inside its sandbox: HOME, XDG paths and
# the session bus are private, and the test refuses to run if any Trash of this
# user exists on a mounted filesystem outside the sandbox. The real Trash is
# never listed, changed or emptied. UNITYQT_TRASH_TOPDIR=/path/on/another/volume
# optionally exercises a second volume's .Trash-UID (removed afterwards; refused
# if one already exists there).
# Evidence: evidence/standalone-launcher-trash-*/ (summary.txt, logs, PNGs).
set -euo pipefail
cd "$(dirname "$0")"
mode=${1:-fixture}
mkdir -p evidence sandbox
dir=$(mktemp -d "$PWD/evidence/standalone-launcher-trash-XXXXXXXX")
{ git rev-parse HEAD; git status --porcelain --untracked-files=no; dpkg-query -W libkf6kiocore6 kwin-wayland qt6-base-dev 2>&1 || :; } \
    > "$dir/environment.txt"
uid=$(id -u)

if [[ $mode == --live ]]; then
    unit=plasma-plasmashell.service
    root=/usr/local/share/unityqt-standalone
    [[ -f "$XDG_RUNTIME_DIR/systemd/user/$unit.d/99-unityqt-session.conf" ]] || { echo "Run inside the UnityQt session." >&2; exit 1; }
    installed=$(cat "$root/revision" 2>/dev/null || :)
    echo "installed $installed" | tee "$dir/summary.txt"
    [[ $installed == "$(git rev-parse HEAD)" ]] || { echo "FAIL installed shell is not HEAD; run update-standalone.sh" | tee -a "$dir/summary.txt"; exit 1; }
    inv=$(systemctl --user show "$unit" -p InvocationID --value)
    journalctl --user --no-pager -o short-iso "_SYSTEMD_INVOCATION_ID=$inv" \
        | grep -E 'UNITYQT_TRASH|"identity":"trash"|UNITYQT_QUICKLIST_ACTIVATE "trash"' > "$dir/journal-trash.txt" || :
    rc=0
    grep -q 'UNITYQT_TRASH_STATE ready' "$dir/journal-trash.txt" && echo "PASS shell-trash-state-ready" || { echo "FAIL shell-trash-state-ready"; rc=1; }
    grep -q 'UNITYQT_TRASH_STATE_ERROR' "$dir/journal-trash.txt" && { echo "FAIL shell-trash-listing-error"; rc=1; } || echo "PASS no-trash-listing-error"
    tail -n 30 "$dir/journal-trash.txt"
    echo "$rc" > "$dir/exit-status.txt"
    echo "Evidence: $dir"
    exit "$rc"
fi | tee -a "$dir/summary.txt"
[[ $mode == --live ]] && exit "${PIPESTATUS[0]}"

cmake -S . -B build/standalone -DUNITY_STANDALONE_TEST=ON > "$dir/configure.log" 2>&1
cmake --build build/standalone --target trash-state-test launcher-popups-test unityqt-launcher-entry-fixture \
    unityqt-desktop-fixture launcher-reorder-test launcher-desktop-test launcher-workspace-scroll-test -j4 > "$dir/build.log" 2>&1
rc=0

# 1. KIO backend in a disposable Trash.
sb=$(mktemp -d "$PWD/sandbox/launcher-trash-XXXXXXXX")
rt=$(mktemp -d /tmp/uqt-trash-XXXXXX)   # short: KIO worker socket path limit
mkdir -p "$sb/home" "$sb/config" "$sb/data" "$sb/cache"
topdir=${UNITYQT_TRASH_TOPDIR:-}
cleanup() {
    chmod -R u+w "$sb" 2>/dev/null || :
    rm -rf "$sb" "$rt"
    [[ -n $topdir && -f $dir/topdir-created ]] && rm -rf "$topdir/.Trash-$uid"
    return 0
}
trap cleanup EXIT
if [[ -n $topdir ]]; then
    [[ -e $topdir/.Trash-$uid ]] && { echo "Refusing: $topdir/.Trash-$uid exists." | tee -a "$dir/summary.txt"; exit 1; }
    touch "$dir/topdir-created"
fi
env -i PATH=/usr/bin:/bin LANG=C.UTF-8 HOME="$sb/home" XDG_CONFIG_HOME="$sb/config" XDG_DATA_HOME="$sb/data" \
    XDG_CACHE_HOME="$sb/cache" XDG_RUNTIME_DIR="$rt" QT_QPA_PLATFORM=offscreen UNITYQT_TRASH_PRIVATE_BUS=1 \
    timeout 240 dbus-run-session -- build/standalone/trash-state-test "$sb" ${topdir:+"$topdir"} > "$dir/backend.log" 2>&1 || rc=1
echo "backend $(grep -h '^RESULT' "$dir/backend.log" || echo 'RESULT missing')" | tee -a "$dir/summary.txt"

# 2. Launcher fixtures at five scales (evidence level: offscreen fixture).
fixture=$(mktemp -d "$PWD/sandbox/launcher-trash-fixture-XXXXXXXX")
mkdir -p "$fixture/ui/generated"
cp containments/launcher/contents/ui/LauncherSurface.qml standalone/StandaloneLauncher.qml standalone/LauncherMediaPlayers.qml "$fixture/ui/"
echo 'var files = {};' > "$fixture/ui/generated/assets.js"
printf '{"screens":[{"name":"eDP-1","x":0,"y":0,"width":1366,"height":768,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1}]}\n' > "$fixture/screens.json"
for scale in 1 1.25 1.5 1.75 2; do
    for test in popups reorder desktop scroll; do
        d=$fixture/run-$scale-$test; mkdir -p "$d/config" "$d/data/applications" "$d/cache" "$d/rt"; chmod 700 "$d/rt"
        case $test in
        popups) sed "s|@MARKER@|$d/action-marker|g" tests/fixtures/org.unityqt.popupfixture.desktop.in \
                    > "$d/data/applications/org.unityqt.popupfixture.desktop"
                cmd=(dbus-run-session -- build/standalone/launcher-popups-test "$fixture/ui" "$dir/popups-$scale"
                     org.unityqt.popupfixture.desktop "$d/action-marker") ;;
        reorder) cmd=(build/standalone/launcher-reorder-test "$fixture/ui") ;;
        desktop) cmd=(build/standalone/launcher-desktop-test "$fixture/ui") ;;
        scroll) cmd=(build/standalone/launcher-workspace-scroll-test "$fixture/ui") ;;
        esac
        env -u DBUS_SESSION_BUS_ADDRESS -u WAYLAND_DISPLAY -u DISPLAY XDG_CONFIG_HOME="$d/config" XDG_DATA_HOME="$d/data" \
            XDG_CACHE_HOME="$d/cache" XDG_RUNTIME_DIR="$d/rt" QT_QPA_PLATFORM="offscreen:configfile=$fixture/screens.json" \
            QT_SCALE_FACTOR=$scale QT_QUICK_BACKEND=software timeout 180 "${cmd[@]}" > "$dir/$test-$scale.log" 2>&1 || rc=1
        echo "$test $scale $(grep -h '^RESULT' "$dir/$test-$scale.log" || echo 'RESULT missing')" | tee -a "$dir/summary.txt"
    done
done
rm -rf "$fixture"
echo "$rc" > "$dir/exit-status.txt"
echo "exit $rc; evidence: $dir" | tee -a "$dir/summary.txt"
exit "$rc"
