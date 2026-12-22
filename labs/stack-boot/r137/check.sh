#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
sed '/^#include "hardware\//d; /^#include "pico\//d; /^bool extra(/,$d' card.c >build/reader.inc
cc -std=c11 -I. -Ibuild -Wall -Wextra -Werror -Wno-unused-variable faults.c -o build/faults
build/faults
