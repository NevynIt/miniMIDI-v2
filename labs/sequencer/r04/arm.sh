#!/usr/bin/env bash
# Cross-compile the portable player and codec. No firmware, SDK, or device.
set -eu
cd "$(dirname "$0")/.."
for cpu in cortex-m33 cortex-m0plus; do
  dir=build/r04/$cpu
  mkdir -p "$dir"
  flags=(-std=c++17 -Iinclude -mcpu="$cpu" -mthumb -Os -fno-rtti -fno-exceptions -fstack-usage)
  if [[ $cpu == cortex-m33 ]]; then
    flags+=(-march=armv8-m.main+fp+dsp -mfloat-abi=softfp -mcmse)
  fi
  for unit in transport player record editor; do
    arm-none-eabi-g++ "${flags[@]}" -c "src/$unit.cpp" -o "$dir/$unit.o"
  done
  arm-none-eabi-g++ "${flags[@]}" -x c++ -c -o "$dir/score.o" - <<'CPP'
#include "r04/project.hpp"
mini::CueTrack cues;
mini::Sequencer player;
bool save(mini::score::Write write) { return mini::score::save(player, write); }
bool load(mini::score::Read read) { return mini::score::load(player, cues, read); }
CPP
  echo "$cpu"
  arm-none-eabi-size -t "$dir"/{transport,player,record,editor,score}.o
  arm-none-eabi-nm --radix=d --print-size --demangle "$dir/score.o" | grep -E ' [BD] (player|cues)$'
  grep -E 'Sequencer::(cycle|service)\(' "$dir/player.su" | cut -c1-128
done
