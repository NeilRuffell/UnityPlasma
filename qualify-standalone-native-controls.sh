#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export UNITYQT_NATIVE_MENU_GATE=1
bash qualify-standalone-menu-signals.sh
