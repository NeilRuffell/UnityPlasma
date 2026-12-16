#!/usr/bin/env bash
# Stage, qualify and update only the live standalone shell; restore previous payload on failure.
set -euo pipefail
cd "$(dirname "$0")"
rollback_test=0
if [[ $# == 2 && $1 == --qualify-rollback ]]; then
    rollback_test=1
    supplied_manifest=$(realpath "$2")
elif [[ $# != 0 ]]; then
    echo "Usage: update-standalone.sh [--qualify-rollback MANIFEST]" >&2; exit 2
fi
root=/usr/local/share/unityqt-standalone
unit=plasma-plasmashell.service
[[ $(id -u) != 0 && -f "$XDG_RUNTIME_DIR/systemd/user/plasma-plasmashell.service.d/99-unityqt-session.conf" ]]
[[ -z $(git status --porcelain --untracked-files=no) ]]
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-live-update-XXXXXXXX")
archive="$HOME/unityplasma-${dir##*/}.zip"
prepared=0
stopped=0
# KIO workers are shell-owned helper processes, not independently launched apps.
# Match the canonical system executable and ownership, never a process name alone.
is_kio_worker() {
    local child=$1 exe owner
    exe=$(readlink -f "/proc/$child/exe") || return 1
    [[ "$exe" =~ ^/usr/lib/[^/]+/libexec/kf6/kioworker$ || "$exe" == /usr/libexec/kf6/kioworker ]] || return 1
    [[ -f "$exe" && ! -w "$exe" ]] || return 1
    owner=$(stat -Lc '%u' "$exe") || return 1
    [[ "$owner" == 0 && $(stat -Lc '%u' "/proc/$child") == "$(id -u)" ]] || return 1
    dpkg-query -S "$exe" >/dev/null 2>&1
}
safe_stop() {
    local pid cg pids child i
    local -a unknown helpers
    pid=$(systemctl --user show "$unit" -p MainPID --value)
    cg=$(systemctl --user show "$unit" -p ControlGroup --value)
    if [[ "$pid" == 0 ]]; then
        [[ -z "$cg" || ! -d "/sys/fs/cgroup$cg" ]] && return 0
    fi
    [[ "$cg" == /user.slice/* && -d "/sys/fs/cgroup$cg" ]] || return 1
    # Permit only the exact shell PID and verified KDE KIO workers in this unit.
    # Ordinary application or unrecognized processes still block the update.
    for ((i=0;i<24;i++)); do
        unknown=()
        helpers=()
        pids=$(find "/sys/fs/cgroup$cg" -name cgroup.procs -exec cat {} + | sort -nu) || return 1
        while IFS= read -r child; do
            [[ -z "$child" || "$child" == "$pid" ]] && continue
            if is_kio_worker "$child"; then helpers+=("$child")
            else unknown+=("$child"); fi
        done <<< "$pids"
        if (( ${#unknown[@]} == 0 )) && { [[ "$pid" == 0 ]] || grep -Fxq "$pid" <<< "$pids"; }; then
            printf 'Shell PID %s; verified KIO worker PIDs: %s\n' "$pid" "${helpers[*]:-none}" | tee -a "$dir/cgroup-guard.log"
            return 0
        fi
        sleep .25
    done
    printf 'Blocked by unrecognized service-group PIDs: %s\n' "${unknown[*]:-none}" | tee -a "$dir/cgroup-guard.log" >&2
    for child in "${unknown[@]}"; do
        ps -p "$child" -o pid=,ppid=,comm= >> "$dir/cgroup-guard.log" 2>/dev/null || :
    done
    return 1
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
if ((rollback_test)); then
    manifest="$supplied_manifest"
    payload=$(cat "$(dirname "$manifest")/staged-path.txt")
    [[ $(cat "$payload/revision") == "$(cat "$root/revision")" ]]
    old_hash=$(sha256sum "$root/unityqt-shell" | cut -d' ' -f1)
    [[ $(sha256sum "$payload/unityqt-shell" | cut -d' ' -f1) == "$old_hash" ]]
    old_revision=$(cat "$root/revision")
    printf 'Controlled rollback using already installed runtime %s\n' "$old_revision" | tee "$dir/stage.log"
else
    bash qualify-standalone-login-stage.sh | tee "$dir/stage.log"
    payload=$(sed -n 's/^Staged payload: //p' "$dir/stage.log")
    manifest=$(sed -n 's/^Staged manifest: //p' "$dir/stage.log")
fi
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
if ((rollback_test)); then
    # Deliberately choose the same automatic rollback operation after readiness.
    # No broken executable or host setting is injected.
    echo "Controlled rollback requested after candidate readiness" > "$dir/rollback-trigger.txt"
    safe_stop
    systemctl --user stop "$unit"
    sudo python3 tools/live-standalone-transaction.py rollback | tee "$dir/rollback.txt"
    prepared=0
    systemctl --user reset-failed "$unit"
    systemctl --user start "$unit"
    ready "$dir/rollback-shell.log"
    restored_pid=$("$root/start-session" --check-active)
    [[ "$restored_pid" != "$new_pid" && "$restored_pid" != "$old_pid" ]]
    [[ $(sha256sum "$root/unityqt-shell" | cut -d' ' -f1) == "$old_hash" ]]
    [[ $(cat "$root/revision") == "$old_revision" ]]
    [[ $(systemctl --user show plasma-kwin_wayland.service -p MainPID --value) == "$kwin_pid" ]]
    [[ $(busctl --user call org.freedesktop.DBus /org/freedesktop/DBus org.freedesktop.DBus GetNameOwner s org.kde.KWin) == "$kwin_owner" ]]
    python3 tools/live-window-snapshot.py "$dir/rollback-windows.json"
    python3 - "$dir" <<'PY'
import json,pathlib,sys
p=pathlib.Path(sys.argv[1])
before={(x["id"],x["pid"]) for x in json.loads((p/"before-windows.json").read_text())}
after={(x["id"],x["pid"]) for x in json.loads((p/"rollback-windows.json").read_text())}
assert before and before<=after, "Existing window identity lost: "+str(before-after)
print("PASS: retained",len(before),"ordinary windows after rollback")
PY
    { printf 'KWin PID %s owner %s\nRestored shell PID %s\n' "$kwin_pid" "$kwin_owner" "$restored_pid"; printf 'Restored revision %s\nRestored executable SHA256 %s\n' "$old_revision" "$old_hash"; } > "$dir/restored.txt"
    echo "PASS: controlled rollback restored prior binary and all existing window identities." | tee "$dir/result.txt"
else
    sudo python3 tools/live-standalone-transaction.py finish | tee "$dir/commit.log"
    prepared=0
    echo "PASS: shell-only update, identical KWin and existing window identities." | tee "$dir/result.txt"
fi
