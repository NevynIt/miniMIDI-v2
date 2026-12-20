#!/usr/bin/env bash
# Portable objects only. No SDK, device, storage or audio.
set -eu
cd "$(dirname "$0")/.."
for cpu in cortex-m33 cortex-m0plus; do
  dir=build/r24/$cpu
  mkdir -p "$dir"
  flags=(-std=c++17 -Iinclude -mcpu="$cpu" -mthumb -Os -fno-rtti -fno-exceptions -fstack-usage)
  if [[ $cpu == cortex-m33 ]]; then
    flags+=(-march=armv8-m.main+fp+dsp -mfloat-abi=softfp -mcmse)
  fi
  for source in transport player record editor; do
    arm-none-eabi-g++ "${flags[@]}" -c "src/$source.cpp" -o "$dir/$source.o"
  done
  arm-none-eabi-g++ "${flags[@]}" -x c++ -c -o "$dir/capture.o" - <<'CPP'
#include "r24/rack.hpp"
#include "mini/cues.hpp"
using namespace afterimage;
Sequencer song;
CueTrack cues;
History history;
Tape take;
Rack live, saved;
void begin(){ history.begin({0,0,0,live.bpm},live); }
void mark(PlayedBar b){ history.boundary(b,live,live.complete()); }
bool push(Gesture g){live.accept(g); return history.push(g);}
Window keep(){return history.recover(take,saved);}
Result edit(Id i, Gesture g){return take.update(i,g);}
CPP
  echo "$cpu"
  arm-none-eabi-size -t "$dir"/{transport,player,record,editor,capture}.o
  arm-none-eabi-nm --radix=d --print-size --demangle "$dir/capture.o" | grep -E ' [BD] (song|cues|history|take|saved|live)$'
done
