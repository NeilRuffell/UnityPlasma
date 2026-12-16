#!/usr/bin/env bash
# Stage, qualify and update only the live standalone shell; restore previous payload on failure.
set -euo pipefail
cd "$(dirname "$0")"
root=/usr/local/share/unityqt-standalone
unit=plasma-plasmashell.service
[[ $(id -u) != 0 && -f "$XDG_RUNTIME_DIR/systemd/user/plasma-plasmashell.service.d/99-unityqt-session.conf" ]]
[[ -z $(git status --porcelain --untracked-files=no) ]]
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-live-update-XXXXXXXX")
archive="$HOME/unityplasma-${dir##*/}.zip"
prepared=0
stopped=0
safe_stop() {
    local pid cg pids
    pid=$(systemctl --user show "$unit" -p MainPID --value)
    cg=$(systemctl --user show "$unit" -p ControlGroup --value)
    if [[ "$pid" == 0 ]]; then
        [[ -z "$cg" || ! -d "/sys/fs/cgroup$cg" ]] && return 0
    fi
    [[ "$cg" == /user.slice/* && -d "/sys/fs/cgroup$cg" ]] || return 1
    pids=$(find "/sys/fs/cgroup$cg" -name cgroup.procs -exec cat {} + | sort -nu)
    [[ "$pids" == "$pid" || ( "$pid" == 0 && -z "$pids" ) ]]
}
ready() {
    local id
    for ((i=0;i<25;i++)); do
        id=$(systemctl --user show "$unit" -p InvocationID --value)
        journalctl --user --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$id" > "$1" 2>&1 || :
        if systemctl --user is-active --quiet "$unit" && grep -q 'UNITYQT_RELEASE_READY .*nativeActions true' "$1"; then
            return 0
        fi
        sleep 1
    done
    return 1
}
finish() {
    rc=$?
    trap - EXIT INT TERM
    set +e
    if ((prepared)); then
        if ((stopped)); then
            if safe_stop && systemctl --user stop "$unit" && sudo python3 tools/live-standalone-transaction.py rollback && systemctl --user reset-failed "$unit" && systemctl --user start "$unit" && ready "$dir/rollback-shell.log"; then
                echo "Previous shell restored" | tee "$dir/rollback.txt"
            else
                echo "Rollback incomplete; transaction retained if possible. Do not log out; send evidence." | tee "$dir/rollback.txt"
            fi
        else
            sudo python3 tools/live-standalone-transaction.py rollback > "$dir/cancel.log" 2>&1
        fi
    fi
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
trap 'exit 130' INT
trap 'exit 143' TERM
kwin_pid=$(systemctl --user show plasma-kwin_wayland.service -p MainPID --value)
kwin_owner=$(busctl --user call org.freedesktop.DBus /org/freedesktop/DBus org.freedesktop.DBus GetNameOwner s org.kde.KWin)
old_pid=$("$root/start-session" --check-active)
[[ "$kwin_pid" != 0 && "$old_pid" != 0 ]]
{ git rev-parse HEAD; printf 'KWin PID %s owner %s\nShell PID %s\n' "$kwin_pid" "$kwin_owner" "$old_pid"; } > "$dir/before.txt"
safe_stop || { echo "Other processes in shell service cgroup; refusing update." >&2; exit 1; }
# Qualify snapshot capability before spending time staging.
python3 tools/live-window-snapshot.py "$dir/preflight-windows.json" 2>&1 | tee "$dir/snapshot-preflight.log"
bash qualify-standalone-login-stage.sh | tee "$dir/stage.log"
payload=$(sed -n 's/^Staged payload: //p' "$dir/stage.log")
manifest=$(sed -n 's/^Staged manifest: //p' "$dir/stage.log")
[[ "$payload" == "$PWD/sandbox/standalone-login-stage-"*/payload && "$manifest" == "$PWD/evidence/standalone-login-stage-"*/payload-manifest.json ]]
cp "$manifest" "$dir/payload-manifest.json"
sudo -v
sudo python3 tools/live-standalone-transaction.py prepare "$payload" "$manifest" | tee "$dir/prepare.log"
prepared=1
python3 tools/live-window-snapshot.py "$dir/before-windows.json"
[[ $("$root/start-session" --check-active) == "$old_pid" ]]
safe_stop || { echo "Other processes joined shell service cgroup; refusing update." >&2; exit 1; }
stopped=1
systemctl --user stop "$unit"
sudo python3 tools/live-standalone-transaction.py switch
systemctl --user reset-failed "$unit"
systemctl --user start "$unit"
ready "$dir/new-shell.log"
new_pid=$("$root/start-session" --check-active)
[[ "$new_pid" != "$old_pid" && "$new_pid" != 0 ]]
[[ $(systemctl --user show plasma-kwin_wayland.service -p MainPID --value) == "$kwin_pid" ]]
[[ $(busctl --user call org.freedesktop.DBus /org/freedesktop/DBus org.freedesktop.DBus GetNameOwner s org.kde.KWin) == "$kwin_owner" ]]
[[ $(busctl --user call org.freedesktop.DBus /org/freedesktop/DBus org.freedesktop.DBus NameHasOwner s org.kde.plasmashell) == 'b false' ]]
python3 tools/live-window-snapshot.py "$dir/after-windows.json"
python3 - "$dir" <<'PY'
import json,pathlib,sys
p=pathlib.Path(sys.argv[1])
before={(x["id"],x["pid"]) for x in json.loads((p/"before-windows.json").read_text())}
after={(x["id"],x["pid"]) for x in json.loads((p/"after-windows.json").read_text())}
assert before and before<=after, "Existing window identity lost: "+str(before-after)
print("PASS: retained",len(before),"ordinary windows")
PY
{ printf 'KWin PID %s owner %s\nShell PID %s\n' "$kwin_pid" "$kwin_owner" "$new_pid"; cat "$root/revision"; } > "$dir/after.txt"
sudo python3 tools/live-standalone-transaction.py finish | tee "$dir/commit.log"
prepared=0
echo "PASS: shell-only update, identical KWin and existing window identities." | tee "$dir/result.txt"
