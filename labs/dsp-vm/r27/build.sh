#!/usr/bin/env bash
# Build local targets only. No USB, HTTP, audio, browser or live ports.
set -euo pipefail
cd "$(dirname "$0")/.."
source r27/flags.sh
python3 r27/prepare.py
python3 tools/table.py "$b"/sine.inc 1 16
python3 tools/fm_table.py "$b"/fm.inc
if [[ ${1:-} != --web ]]; then
    c++ "${flags[@]}" -O2 -Wall -Wextra -Werror r27/perform.cpp "${sources[@]}" -o "$b"/perform
    "$b"/perform --test
    if [[ ${NATIVE_ONLY:-0} == 1 ]]; then exit; fi
fi
if ! command -v em++ >/dev/null; then source /opt/emsdk/emsdk_env.sh >/dev/null; fi
em++ "${flags[@]}" -O3 "${sources[@]}" --no-entry -sFILESYSTEM=0 -sSTACK_SIZE=524288 \
  -sSINGLE_FILE=1 -sMODULARIZE=1 -sEXPORT_NAME=Undertow -sENVIRONMENT=web,node \
  -sEXPORTED_FUNCTIONS=_reset_take,_patch_take,_pull_take,_clipped -o "$b"/music.js
