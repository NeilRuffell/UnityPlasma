#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export UNITYQT_MENU_SIGNAL_GATE=1
bash qualify-standalone-tray-signals.sh
