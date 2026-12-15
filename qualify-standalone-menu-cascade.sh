#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export UNITYQT_MENU_CASCADE_GATE=1
bash qualify-standalone-menu-interaction.sh
