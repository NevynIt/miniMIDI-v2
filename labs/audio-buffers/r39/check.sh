#!/bin/bash
# Rebuild or replay without opening any probe port.
set -euo pipefail
cd "$(dirname "$0")/.."
bash r39/build.sh
g++ -std=c++20 -Wall -Wextra -Werror -O1 -fsanitize=address,undefined -fno-omit-frame-pointer r39/model.cpp -o build/r39/model
build/r39/model
python3 -B r39/bench.py
python3 -B r39/analyze.py
python3 -B r39/test.py
node --check r39/view.js
