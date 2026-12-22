#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
source r132/flags.sh
stop_check
g++ "${cpp[@]}" "${inc[@]}" r133/check.cpp r132/fixed.cpp -o build-r133/reference
build-r133/reference >build-r133/host.txt
python3 r133/summarize.py "$@"
