#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/r81
g++ -std=c++20 -Wall -Wextra -Werror -O1 -no-pie -fsanitize=address,undefined -fno-omit-frame-pointer r81/model.cpp -o build/r81/model
timeout -k 1s 10s build/r81/model | python3 -B r81/model.py
