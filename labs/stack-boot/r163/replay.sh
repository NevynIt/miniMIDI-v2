#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
for i in 0 1 2 3;do
 g++ -std=c++20 -g -O1 -Wall -Wextra -Werror -fno-omit-frame-pointer -fsanitize=address,undefined -no-pie -Ibuild/inputs -Ibuild/inputs/r112 -DR163_BOARD=$i replay.cpp -o build/replay$i
 UBSAN_OPTIONS=halt_on_error=1 build/replay$i build/config$i
done
g++ -std=c++20 -g -O1 -Wall -Wextra -Werror -fno-omit-frame-pointer -fsanitize=address,undefined -no-pie -Ibuild/inputs -Ibuild/inputs/r112 -DR163_BOARD=0 concert.cpp build/inputs/runtime/engine.cpp -o build/concert
UBSAN_OPTIONS=halt_on_error=1 build/concert
