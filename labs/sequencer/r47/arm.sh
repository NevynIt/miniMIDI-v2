#!/usr/bin/env bash
# Compile and partially link the shared firmware objects only. No device I/O.
set -euo pipefail
cd "$(dirname "$0")/.."
for cpu in cortex-m0plus cortex-m33; do
  dir=build/r47/$cpu
  mkdir -p "$dir"
  flags=(-Iinclude -Ir47 -Ibuild/r47 -std=c++17 -mcpu="$cpu" -mthumb -Os -fno-rtti -fno-exceptions -fstack-usage)
  if [[ $cpu == cortex-m33 ]]; then
    flags+=(-march=armv8-m.main+fp+dsp -mfloat-abi=softfp -mcmse)
  fi
  for source in transport player record editor; do
    arm-none-eabi-g++ "${flags[@]}" -c src/"$source".cpp -o "$dir/$source.o"
  done
  arm-none-eabi-g++ "${flags[@]}" -x c++ -c -o "$dir/owner.o" - <<'CPP'
#include "night.hpp"
#include <new>
using namespace night;
Sequencer song;
CueTrack cues;
alignas(Deck) unsigned char memory[sizeof(Deck)];
Deck *deck;
bool setup(Sink output) {
  if(!night::load(song,cues)) return false;
  deck = new(memory) Deck(song,musical,output);
  return true;
}
Result receive(Midi m){return deck->input(m);}
Result settings(Settings s){return deck->configure(s);}
Applied state(){return deck->read();}
Result play(){return deck->play();}
Result record(){return deck->record(target);}
Result launch(int n){return deck->scene(n);}
void stop(){deck->stop();}
void panic(){deck->panic();}
void resume(){deck->resumeInput();}
Result one(){return deck->one();}
Window capture(){return deck->keepEight();}
Result edit(Id id,Gesture g){return deck->kept.update(id,g);}
CPP
  arm-none-eabi-ld -r "$dir"/{owner,transport,player,record,editor}.o -o "$dir/combined.o"
  echo "$cpu"
  arm-none-eabi-size "$dir/combined.o"
  arm-none-eabi-nm --radix=d --print-size --demangle "$dir/combined.o" | grep -E ' [BDrR] (song|cues|memory|night8)$'
  if arm-none-eabi-nm -C -u "$dir/combined.o" | grep -E 'mini::|operator new|malloc'; then exit 1; fi
done
