#!/usr/bin/env bash
# Small freestanding ARM link probes. Leave all target hardware untouched.
set -euo pipefail
cd "$(dirname "$0")"
test ! -e /tmp/minimidi-watch-20261219/STOP
out=../build-r117
mkdir -p "$out"
printf 'core,role,text,data,bss,largestIndividualStackFrame\n' > "$out/arm.csv"
for arch in cortex-m33 cortex-m0plus; do
  for role in alpha worker; do
    flags=(-mcpu="$arch" -mthumb -mfloat-abi=soft -Os -fno-unwind-tables -fno-exceptions
      -fno-rtti -std=c++17 -ffreestanding -Wall -Wextra -Werror)
    if [[ "$role" == worker ]]; then flags+=(-DWORKER); fi
    name=$out/$arch-$role
    arm-none-eabi-g++ "${flags[@]}" -fstack-usage -c target.cpp -o "$name.o"
    arm-none-eabi-g++ "${flags[@]}" -nostartfiles -nostdlib -Wl,-e,stage,-Map,"$name.map" \
      -o "$name.elf" "$name.o" -lc -lgcc
    test -z "$(arm-none-eabi-nm -u "$name.elf")"
    size=$(arm-none-eabi-size "$name.elf" | awk 'NR==2 {print $1","$2","$3}')
    stack=$(awk -F '\t' '$2>m{m=$2}END{print m}' "$name.su")
    printf '%s,%s,%s,%s\n' "$arch" "$role" "$size" "$stack" >> "$out/arm.csv"
  done
done
cat "$out/arm.csv"
