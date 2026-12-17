#!/usr/bin/env bash
# Runs workspace-navigation-test against a nested virtual kwin_wayland on a
# private D-Bus session with fresh XDG paths (no input, no host desktops,
# no host kwinrc). Usage: run-workspace-navigation-test.sh TEST_BINARY OUT_DIR
set -euo pipefail
bin=$(realpath "$1"); out=$2
mkdir -p "$out"; out=$(realpath "$out")
d=$(mktemp -d "${TMPDIR:-/tmp}/unityqt-wsnav-XXXXXXXX")
trap 'rm -rf "$d"' EXIT
mkdir -p "$d/config" "$d/data" "$d/cache" "$d/state" "$d/rt"; chmod 700 "$d/rt"
cat > "$d/inner.sh" <<'IN'
#!/usr/bin/env bash
set -u
kwin_wayland --virtual --width 1024 --height 768 --no-lockscreen --socket wayland-wsnav > "$OUT/kwin.log" 2>&1 &
kwin=$!
for ((i=0;i<100;i++)); do busctl --user status org.kde.KWin >/dev/null 2>&1 && break; sleep .1; done
QT_QPA_PLATFORM=offscreen timeout 120 "$BIN" > "$OUT/navigation.log" 2>&1
rc=$?
kill "$kwin" 2>/dev/null; wait "$kwin" 2>/dev/null
exit "$rc"
IN
env -i HOME="$HOME" PATH=/usr/bin:/bin LANG=C.UTF-8 XDG_RUNTIME_DIR="$d/rt" XDG_CONFIG_HOME="$d/config" \
    XDG_DATA_HOME="$d/data" XDG_CACHE_HOME="$d/cache" XDG_STATE_HOME="$d/state" BIN="$bin" OUT="$out" \
    KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 \
    dbus-run-session -- bash "$d/inner.sh"
