#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh >/dev/null; fi
em++ -std=c++17 -O3 -Isrc src/{sim,dap,core}.cpp --no-entry -sENVIRONMENT=web -sMODULARIZE=1 -sEXPORT_NAME=ProbeLab \
  -sEXPORTED_FUNCTIONS=_simulate,_value -sEXPORTED_RUNTIME_METHODS=cwrap -o web/probe.js
sed -i 's/[[:space:]]*$//' web/probe.js
