#!/bin/bash
# Host checks only. No probe, USB or audio access.
set -euo pipefail
cd "$(dirname "$0")/.."
export PYTHONDONTWRITEBYTECODE=1
bash r39/build.sh r81
bash r81/model.sh
g++ -std=c++20 -Wall -Wextra -Werror -O2 r81/allocator.cpp -o build/r81/allocator
build/r81/allocator
python3 r81/trial.py
python3 r81/archive.py
python3 r81/test.py
node --check r81/view.js
for target in stream dense aligned; do
    bash r39/build.sh "r81/$target"
    if test "$target" = stream; then python3 r81/long.py; else python3 "r81/$target.py"; fi
    flags=(-DSTREAM_PCM)
    if test "$target" != stream; then flags+=(-DDENSE_PCM); fi
    g++ "${flags[@]}" -std=c++20 -Wall -Wextra -Werror -O2 r81/continuous.cpp -o "build/r81/$target/sim"
    "build/r81/$target/sim"
done
python3 r81/test_loads.py
python3 r81/loads.py
node r81/allocator.test.js
