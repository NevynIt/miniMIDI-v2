#!/bin/bash
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1
if ! python3 -c 'import unicorn' 2>/dev/null;then
 export PYTHONPATH=/workspace/labs/probe-hub/labs/probe-hub/build/yd-pre-console/emul
fi
python3 emulate.py "$@"
