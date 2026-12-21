#!/usr/bin/env bash
# No board access. The only serial file descriptors are created by pty.openpty().
set -euo pipefail
cd "$(dirname "$0")/.."
stop=/tmp/minimidi-watch-20261219/STOP
check_request() { if [[ -e "$stop" || -L "$stop" ]]; then echo STOP; exit 1; fi; }
check_request
mb=${PICO_SDK_PATH:-/opt/pico-sdk}/lib/mbedtls
for name in sha256 platform_util; do
    gcc -O2 -I"$mb/include" -c "$mb/library/$name.c" -o "build/r80/$name.o"
done
g++ -std=c++20 -Wall -Wextra -Werror -O2 -I"$mb/include" r80/sim.cpp build/r80/{sha256,platform_util}.o -o build/r80/sim
check_request
python3 r80/upload.py inspect artifacts/miniMIDI-WeAct-Studio.uf2
python3 -u r80/check.py
check_request
bash r08/check.sh
