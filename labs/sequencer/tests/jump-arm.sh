#!/usr/bin/env bash
# Compile the portable core only. No SDK, physical board or external memory.
set -eu
cd "$(dirname "$0")/.."
for cpu in cortex-m33 cortex-m0plus; do
  dir=build/r03/$cpu
  mkdir -p "$dir"
  flags=(-std=c++17 -Iinclude -mcpu="$cpu" -mthumb -Os -fno-rtti -fno-exceptions -fstack-usage)
  if [[ $cpu == cortex-m33 ]]; then
    flags+=(-march=armv8-m.main+fp+dsp -mfloat-abi=softfp -mcmse)
  fi
  for unit in transport player record editor; do
    arm-none-eabi-g++ "${flags[@]}" -c "src/$unit.cpp" -o "$dir/$unit.o"
  done
  printf '#include "mini/sequencer.hpp"\nmini::Sequencer player;\n' |
    arm-none-eabi-g++ "${flags[@]}" -x c++ -c -o "$dir/state.o" -
  echo "$cpu"
  arm-none-eabi-size "$dir"/{transport,player,record,editor,state}.o
  arm-none-eabi-nm --radix=d --print-size --demangle "$dir/transport.o" | grep ' T mini::Sequencer::seek('
  grep 'Sequencer::seek(' "$dir/transport.su"
done
