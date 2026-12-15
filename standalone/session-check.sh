#!/usr/bin/env bash
# Read-only physical session audit. Never exercise power actions.
set -euo pipefail
root=/usr/local/share/unityqt-standalone
[[ $(id -u) != 0 ]] || exit 1
dir=$(mktemp -d)
archive="$HOME/unityplasma-standalone-physical-${dir##*.}.zip"
finish() {
    rc=$?
    trap - EXIT
    exec 1>&3 2>&3
    cat "$dir/check.log"
    printf '%s\n' "$rc" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib,sys,zipfile
p=pathlib.Path(sys.argv[1])
with zipfile.ZipFile(sys.argv[2],"x",compression=zipfile.ZIP_DEFLATED) as z:
    for f in sorted(p.iterdir()):
        if f.is_file(): z.write(f,f.name)
PY
    rm -rf "$dir"
    printf 'Evidence: %s\n' "$archive"
    exit "$rc"
}
exec 3>&1
trap finish EXIT
exec > "$dir/check.log" 2>&1
cat "$root/revision"
printf 'Session: %s / %s\n' "${DESKTOP_SESSION-}" "${XDG_SESSION_TYPE-}"
unit=plasma-plasmashell.service
systemctl --user show "$unit" -p MainPID -p Type -p BusName -p ActiveState -p ExecStart -p DropInPaths -p InvocationID > "$dir/route.log"
cat "$dir/route.log"
pid=$("$root/start-session" --check-active)
printf 'UnityQt shell PID: %s\n' "$pid"
inv=$(systemctl --user show "$unit" -p InvocationID --value)
[[ -n "$inv" && "$inv" != 00000000000000000000000000000000 ]]
journalctl --user --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$inv" > "$dir/shell.log" 2>&1
grep -F 'UNITYQT_RELEASE_READY' "$dir/shell.log"
grep -F 'nativeActions true' "$dir/shell.log"
grep -F 'UNITYQT_WINDOW_PROTOCOL_BOUND' "$dir/shell.log"
if pgrep -u "$(id -u)" -x plasmashell; then echo "FAIL: plasmashell process exists"; exit 1; fi
owner() { busctl --user call org.freedesktop.DBus /org/freedesktop/DBus org.freedesktop.DBus NameHasOwner s "$1"; }
{
    for n in org.kde.KWin org.kde.plasmashell org.kde.ksmserver org.freedesktop.ScreenSaver org.kde.Solid.PowerManagement org.kde.StatusNotifierWatcher com.canonical.AppMenu.Registrar org.kde.LogoutPrompt org.kde.Shutdown; do
        printf '%s ' "$n"; owner "$n"
    done
} > "$dir/owners.log"
cat "$dir/owners.log"
[[ $(owner org.kde.plasmashell) == 'b false' ]]
for n in org.kde.KWin org.kde.ksmserver org.freedesktop.ScreenSaver org.kde.StatusNotifierWatcher com.canonical.AppMenu.Registrar; do
    [[ $(owner "$n") == 'b true' ]]
done
for u in plasma-kwin_wayland.service plasma-ksmserver.service plasma-kded6.service plasma-powerdevil.service plasma-polkit-agent.service; do
    systemctl --user show "$u" -p Id -p MainPID -p ActiveState
    [[ $(systemctl --user is-active "$u") == active ]]
done
kscreen-doctor -o > "$dir/outputs.log" 2>&1
cat "$dir/outputs.log"
python3 - <<'PY'
import hashlib,json,os,pathlib
p=pathlib.Path(os.environ["XDG_RUNTIME_DIR"])/"unityqt-standalone/route.json"
r=json.loads(p.read_text())
cfg=pathlib.Path(os.environ.get("XDG_CONFIG_HOME") or pathlib.Path.home()/".config")
for n,before in r["stock_hashes"].items():
    f=cfg/n
    after=hashlib.sha256(f.read_bytes()).hexdigest() if f.is_file() else None
    print(n,"unchanged" if before==after else "changed")
    assert before==after,n
PY
echo 'PASS: direct standalone runtime ready, native core services active and stock configuration unchanged.'
