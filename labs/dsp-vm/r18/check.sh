#!/usr/bin/env bash
# Offline DSP checks. No devices or network required.
set -euo pipefail
cd "$(dirname "$0")/.."
source r18/flags.sh
check_stop() { test ! -e /tmp/minimidi-watch-20261219/STOP; test ! -L /tmp/minimidi-watch-20261219/STOP; }
check_stop
python3 r18/prepare.py
mkdir -p "$b/results" "$b/san/results"
build() {
  c++ "${flags[@]}" -g "$@" r18/{trial,count}.cpp "${sources[@]}"
}
build -O2 -Wall -Wextra -Werror -o "$b"/trial
(cd "$b" && ./trial)
check_stop
build -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie -no-pie -o "$b"/san/trial
(cd "$b/san" && ./trial short)
for csv in trials boundaries rollback; do
  cmp "$b/results/$csv.csv" "$b/san/results/$csv.csv"
done
check_stop
bash r18/web.sh
node r18/parity.cjs
