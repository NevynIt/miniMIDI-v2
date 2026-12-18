#!/bin/bash
# Offline only. No USB, MIDI, audio or board access.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
ulimit -c 0
cxx=${CXX:-g++}
flags=(-std=c++20 -Wall -Wextra -Werror -pedantic)
"$cxx" "${flags[@]}" -O2 check.cpp -o build/check
build/check
"$cxx" "${flags[@]}" -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie check.cpp -o build/safe
build/safe

# Optional reference comparison with the original native score in this checkout.
if [[ -f ../pico/ferry.cpp && -f ../../usb-descriptors/src/command.hpp ]]; then
    python3 ../pico/tables.py build/ferry-tables.inc
    "$cxx" "${flags[@]}" -O2 -DVERIFY_SOLO -DPATCHBAY_FIXED16 -I../include \
        -I../../usb-descriptors/src -Ibuild check.cpp ../pico/ferry.cpp ../src/engine.cpp -o build/trace
    build/trace
fi
if command -v arm-none-eabi-g++ >/dev/null; then
    for level in Os O3; do
        arm-none-eabi-g++ "${flags[@]}" -mcpu=cortex-m0plus -mthumb -"$level" -fno-exceptions \
            -fno-rtti -fstack-usage -ffunction-sections -c probe.cpp -o "build/$level.o"
        arm-none-eabi-size "build/$level.o"
        awk -F '\t' '/::mixBlock/ { print "Mixer stack " $2 " bytes"; found=1;
            if ($2>=1024 || $3!="static") exit 1 } END { if (!found) exit 1 }' "build/$level.su"
        if arm-none-eabi-nm --undefined-only "build/$level.o" | grep -Eq '(__aeabi_[df]|__aeabi_.*2[fd]|malloc|_Zn[aw])'; then
            echo "Unexpected float or allocation helper in the Pico path" >&2
            exit 1
        fi
    done
fi
node check.cjs "$@"
