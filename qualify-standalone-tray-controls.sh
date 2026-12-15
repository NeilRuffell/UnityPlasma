#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export UNITYQT_TRAY_CONTROLS_GATE=1
bash qualify-standalone-native-controls.sh
