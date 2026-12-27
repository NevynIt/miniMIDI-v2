#!/bin/bash
set -eu
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp lcd.cpp lcd_link.hpp lcd_test.cpp gpio.hpp "$tmp"
cd "$tmp"
sed -i 's|/run/mini-lcd/||g' lcd.cpp lcd_link.hpp
g++ -std=c++20 -I/mnt/data/miniMIDI-parity/R162 lcd_test.cpp -o check
./check
cmp 2.raw 5.raw
cmp 4.raw 6.raw
test "$(sha256sum [0-4].raw |cut -d' ' -f1|sort -u|wc -l)" = 5
echo "Distinct test, splash, timeout, buttons offline and live frames. Timeout and live redraws identical."
