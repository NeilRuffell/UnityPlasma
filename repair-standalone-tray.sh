#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
unit=plasma-plasmashell.service
root=/usr/local/share/unityqt-standalone
[[ $(id -u) != 0 && -f "$XDG_RUNTIME_DIR/systemd/user/plasma-plasmashell.service.d/99-unityqt-session.conf" ]]
[[ $(systemctl --user show "$unit" -p Type --value) == exec ]]
[[ $(systemctl --user show "$unit" -p MainPID --value) == 0 ]]
[[ $(systemctl --user show "$unit" -p ActiveState --value) =~ ^(failed|inactive)$ ]]
[[ -z $(git status --porcelain --untracked-files=no) ]]
busctl --user status org.kde.StatusNotifierWatcher --no-pager || :
old=$(sha256sum "$root/unityqt-shell" | cut -d' ' -f1)
cmake --build build/standalone --target unityqt-shell -j2
if ldd build/standalone/unityqt-shell | grep -Ei 'lib(plasma\.so|plasmaquick\.so|KF6Plasma|taskmanager)|not found'; then exit 1; fi
sudo python3 tools/repair-standalone-tray.py "$old"
systemctl --user reset-failed "$unit"
systemctl --user start "$unit"
sleep 4
systemctl --user status "$unit" --no-pager || :
journalctl --user -b -u "$unit" -n 35 --no-pager
