#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
# This is a qualification only. No sudo, session registration, live shell
# replacement, host layout modification or systemd user-service override.
export UNITY_LOGIN_SHELL_GATE=1
bash qualify-outputs.sh
