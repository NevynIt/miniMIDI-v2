#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
g++ -std=c++17 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Isrc tests/core.cpp src/core.cpp -o build/core-test
build/core-test
PYTHONPATH=host python3 -m unittest discover -s tests -v
for elf in artifacts/zero/*.elf; do python3 tests/check_usb.py "$elf"; done
