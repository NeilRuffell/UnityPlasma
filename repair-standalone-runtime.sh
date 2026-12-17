#!/usr/bin/env bash
# Repair the currently selected, failed standalone shell only. No KWin restart.
set -euo pipefail
cd "$(dirname "$0")"
[[ $(id -u) != 0 ]]
unit=plasma-plasmashell.service
[[ -f "$XDG_RUNTIME_DIR/systemd/user/plasma-plasmashell.service.d/99-unityqt-session.conf" ]]
[[ $(systemctl --user show "$unit" -p Type --value) == exec ]]
[[ $(systemctl --user show "$unit" -p BusName --value) == org.unityqt.Shell ]]
[[ $(systemctl --user show "$unit" -p MainPID --value) == 0 ]]
[[ $(systemctl --user show "$unit" -p ActiveState --value) =~ ^(failed|inactive)$ ]]
[[ -z $(git status --porcelain --untracked-files=no) ]]
python3 tests/test-standalone-routing.py
cmake -S . -B build/standalone -DUNITY_STANDALONE_TEST=ON
cmake --build build/standalone --target unityqt-shell -j2
if ldd build/standalone/unityqt-shell | grep -Ei 'lib(plasma\.so|plasmaquick\.so|KF6Plasma|taskmanager)|not found'; then exit 1; fi
sudo python3 tools/repair-standalone-runtime.py
systemctl --user reset-failed "$unit"
systemctl --user start "$unit"
sleep 3
systemctl --user status "$unit" --no-pager || :
journalctl --user -b -u "$unit" -n 30 --no-pager
