#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
export PYTHONDONTWRITEBYTECODE=1
compiler=${CXX:-g++}
"$compiler" -std=c++17 -Wall -Wextra -Werror -pedantic -O3 src/render.cpp -o build/render
"$compiler" -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -O1 -g tests/core.cpp -o build/core
build/core
python3 tests/compare_test.py
python3 tests/replay.py "$@"
PYTHONPATH="build/tools${PYTHONPATH:+:$PYTHONPATH}" python3 host/latency.py test
