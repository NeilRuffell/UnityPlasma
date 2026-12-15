#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
# Default reproduces normal graphics selection. The optional basic loop is
# a diagnostic comparison only, not an accepted production workaround.
case "$#:${1:-}" in
    0:) export UNITY_NAMESPACE_RENDER_LOOP=default ;;
    1:--basic-render-loop) export UNITY_NAMESPACE_RENDER_LOOP=basic ;;
    *) echo "Usage: bash qualify-config-namespace.sh [--basic-render-loop]" >&2; exit 2 ;;
esac
export UNITY_LOGIN_SHELL_GATE=1 UNITY_RELOAD_GATE=1 UNITY_NAMESPACE_GATE=1
bash qualify-outputs.sh
