#!/usr/bin/env bash
# Invoked only by the private nested child after starting the disposable fixture.
set -euo pipefail
: "${UNITY_EVIDENCE:?}" "${UNITY_HOST_BUS+x}"
[[ "${UNITY_PREVIEW:-}" == 1 ]]
dir="$UNITY_EVIDENCE"
status="$dir/desktop-capture-status.txt"
printf 'attempt started\n' > "$status"
finish() {
    rc=$?
    trap - EXIT
    printf '%s\n' "$rc" > "$dir/desktop-capture-exit-status.txt"
    if [[ "$rc" != 0 ]]; then
        printf 'capture failed or unavailable; see preview-evidence.log\n' > "$status"
    fi
    exit "$rc"
}
trap finish EXIT
[[ -n "${DBUS_SESSION_BUS_ADDRESS:-}" && "$DBUS_SESSION_BUS_ADDRESS" != "$UNITY_HOST_BUS" ]]
[[ -n "${UNITY_HOST_WAYLAND_SOCKET:-}" && -n "${WAYLAND_DISPLAY:-}" && -n "${XDG_RUNTIME_DIR:-}" ]]
case "$WAYLAND_DISPLAY" in
    /*) socket="$WAYLAND_DISPLAY" ;;
    *) socket="$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ;;
esac
[[ -S "$socket" && "$(realpath -e "$socket")" != "$UNITY_HOST_WAYLAND_SOCKET" ]]
sleep 3
# Existing read-only geometry diagnostic, previously exercised by output gate.
geometry() {
    local script_id
    timeout 5 gdbus call --session --dest org.kde.KWin --object-path /Scripting --method org.kde.kwin.Scripting.loadScript "$(realpath tests/output-geometry.js)" unityplasma-preview-geometry > "$dir/preview-geometry-load.log" 2>&1 || return 1
    script_id="$(python3 - "$dir/preview-geometry-load.log" <<'PY'
import pathlib, re, sys
m = re.fullmatch(r"\s*\((?:int32\s+)?(\d+),\)\s*", pathlib.Path(sys.argv[1]).read_text())
if not m:
    raise SystemExit("Invalid nested script ID")
print(m.group(1))
PY
)" || return 1
    timeout 5 gdbus call --session --dest org.kde.KWin --object-path "/Scripting/Script$script_id" --method org.kde.kwin.Script.run > "$dir/preview-geometry-run.log" 2>&1 || return 1
    for ((i=0;i<5;i++)); do
        if grep 'UNITY_KWIN_GEOMETRY ' "$dir/kwin.log" > "$dir/preview-geometry.txt"; then break; fi
        sleep 1
    done
    timeout 5 gdbus call --session --dest org.kde.KWin --object-path /Scripting --method org.kde.kwin.Scripting.unloadScript unityplasma-preview-geometry > "$dir/preview-geometry-unload.log" 2>&1 || true
    [[ -s "$dir/preview-geometry.txt" ]]
}
geometry && geo=0 || geo=1
printf '%s\n' "$geo" > "$dir/preview-geometry-exit-status.txt"
{
    printf 'Configured values (empty = not explicitly configured)\n'
    for key in font menuFont fixed smallestReadableFont; do
        printf '%s=' "$key"
        kreadconfig6 --file kdeglobals --group General --key "$key" || true
    done
    printf 'iconTheme='
    kreadconfig6 --file kdeglobals --group Icons --key Theme || true
    printf 'plasmaTheme='
    kreadconfig6 --file plasmarc --group Theme --key name || true
    if [[ -f "$XDG_CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc" ]]; then
        grep -E '^\[Containments\].*\[Wallpaper\]|^(wallpaperplugin|Image|FillMode)=' "$XDG_CONFIG_HOME/plasma-org.kde.plasma.desktop-appletsrc" || true
    fi
} > "$dir/preview-configured-appearance.txt" 2>&1
# Check the already registered screenshot service, not an activatable fallback.
timeout 5 gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus --method org.freedesktop.DBus.NameHasOwner org.kde.KWin.ScreenShot2 > "$dir/screenshot-service.log"
grep -Fxq '(true,)' "$dir/screenshot-service.log"
command -v spectacle
# Spectacle v6.7.5 uses ScreenShot2 on its current session bus.
# Explicit Wayland, no X11 display, and no host capture fallback.
env -u DISPLAY QT_QPA_PLATFORM=wayland timeout 15 spectacle --background --fullscreen --nonotify --output "$dir/desktop-startup.png" > "$dir/spectacle.log" 2>&1
python3 - "$dir/desktop-startup.png" > "$dir/desktop-startup-metadata.txt" <<'PY'
import hashlib, pathlib, struct, sys
p = pathlib.Path(sys.argv[1])
data = p.read_bytes()
if len(data) < 33 or data[:8] != b"\x89PNG\r\n\x1a\n" or data[12:16] != b"IHDR":
    raise SystemExit("Missing PNG header")
w, h = struct.unpack(">II", data[16:24])
if not w or not h:
    raise SystemExit("Invalid PNG dimensions")
print("width_pixels", w)
print("height_pixels", h)
print("sha256", hashlib.sha256(data).hexdigest())
PY
printf 'startup PNG acquired; visual state and geometry require review\n' > "$status"
