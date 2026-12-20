#!/usr/bin/env bash
# Offline rebuild plus recorded evidence validation. No board runner is invoked.
set -euo pipefail
cd "$(dirname "$0")/.."
stop() { test ! -e /tmp/minimidi-watch-20261219/STOP; test ! -L /tmp/minimidi-watch-20261219/STOP; }
stop
b=build-r17
bash r17/build.sh
python3 -B r17/session.py
stop
source r17/flags.sh
c++ "${flags[@]}" -Wall -Wextra -Werror -O1 -fsanitize=address,undefined -fno-sanitize-recover=all \
 -fno-omit-frame-pointer -fno-pie -no-pie r17/cases.cpp r17/twins.cpp -o "$b/cases"
"$b/cases"
stop
bash r16/build.sh --host
stop
bash r17/integration.sh
stop
python3 r17/evidence.py
