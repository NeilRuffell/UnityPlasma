#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export UNITY_LOGIN_SHELL_GATE=1 UNITY_RELOAD_GATE=1 UNITY_NAMESPACE_GATE=1
bash qualify-outputs.sh
