#!/usr/bin/env bash
# Read-only native API and indicator interaction inventory in the real session.
set -euo pipefail
cd "$(dirname "$0")"
root=/usr/local/share/unityqt-standalone
unit=plasma-plasmashell.service
"$root/start-session" --check-active >/dev/null
mkdir -p evidence
dir=$(mktemp -d "$PWD/evidence/standalone-indicators-XXXXXXXX")
archive="$HOME/unityplasma-${dir##*/}.zip"
finish() {
    rc=$?
    trap - EXIT
    printf '%s\n' "$rc" > "$dir/exit-status.txt"
    python3 - "$dir" "$archive" <<'PY'
import pathlib,sys,zipfile
p=pathlib.Path(sys.argv[1])
with zipfile.ZipFile(sys.argv[2],"x",compression=zipfile.ZIP_DEFLATED) as z:
    for f in sorted(p.iterdir()):
        if f.is_file(): z.write(f,f.name)
PY
    printf 'Evidence: %s\n' "$archive"
    exit "$rc"
}
trap finish EXIT
probe() {
    printf '\n### %s\n' "$*"
    local rc=0
    timeout 12 "$@" 2>&1 || rc=$?
    printf 'exit=%s\n' "$rc"
}
owned() {
    [[ $(busctl "$1" call org.freedesktop.DBus /org/freedesktop/DBus org.freedesktop.DBus NameHasOwner s "$2" 2>/dev/null) == 'b true' ]]
}
inspect() {
    local scope=$1 name=$2
    shift 2
    if ! owned "$scope" "$name"; then printf '%s not owned\n' "$name"; return; fi
    for path in "$@"; do probe busctl "$scope" --no-pager introspect "$name" "$path"; done
}
{
    git rev-parse HEAD
    cat "$root/revision"
    probe dpkg-query -W powerdevil plasma-nm plasma-pa kscreen bluedevil bluez power-profiles-daemon upower network-manager wireplumber pipewire-pulse
    probe wpctl get-volume @DEFAULT_AUDIO_SINK@
    probe wpctl --help
    probe kcmshell6 --list
} > "$dir/native-tools.log"
{
    for name in org.kde.Solid.PowerManagement org.kde.ScreenBrightness org.kde.PowerDevil; do
        if owned --user "$name"; then
            paths=$(timeout 10 busctl --user --list tree "$name" 2>/dev/null || :)
            printf '\n### %s\n%s\n' "$name" "$paths"
            while IFS= read -r path; do
                if [[ "$path" == /* && ( "$path" == *Brightness* || "$path" == *PowerManagement* || "$path" == *PowerProfile* || "$path" == /org/kde/ScreenBrightness* ) ]]; then
                    probe busctl --user --no-pager introspect "$name" "$path"
                fi
            done <<< "$paths"
        fi
    done
    inspect --system org.freedesktop.UPower /org/freedesktop/UPower/devices/DisplayDevice
    inspect --system net.hadess.PowerProfiles /net/hadess/PowerProfiles
    inspect --system org.freedesktop.UPower.PowerProfiles /org/freedesktop/UPower/PowerProfiles
    inspect --system org.bluez /
    inspect --system org.freedesktop.NetworkManager /org/freedesktop/NetworkManager
} > "$dir/native-interfaces.log"
inv=$(systemctl --user show "$unit" -p InvocationID --value)
journalctl --user -b --no-pager -o cat "_SYSTEMD_INVOCATION_ID=$inv" | grep -E 'UNITYQT_(RELEASE_READY|INDICATOR_|NATIVE_INDICATOR_MENU)' > "$dir/indicator-runtime.log" || :
printf 'Read-only native API inventory complete.\n'
