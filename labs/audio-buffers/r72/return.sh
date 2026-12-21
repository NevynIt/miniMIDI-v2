#!/bin/bash
# Repeat the two C→A control failures with the same observer and sessions.
set -euo pipefail
cd "$(dirname "$0")/.."
claim=${1:?live R72 claim}
shift
python3 -Bu r71/run.py --r72 "$claim" --observer B --reverse "$@" \
    aligned aligned aligned lost aligned aligned missed exact aligned interval novote lost \
    aligned lost aligned lost aligned aligned
