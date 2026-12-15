#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export UNITYQT_SESSION_CONTROLS_GATE=1
bash qualify-standalone-tray-controls.sh
