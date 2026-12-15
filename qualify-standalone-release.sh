#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export UNITYQT_RELEASE_GATE=1
bash qualify-standalone-session-controls.sh
