#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export UNITYQT_RELOAD_GATE=1 UNITYQT_TASK_GATE=1 UNITYQT_APP_GATE=1 UNITYQT_DESKTOP_GATE=1 UNITYQT_MENU_GATE=1 UNITYQT_TRAY_GATE=1
bash qualify-standalone.sh
