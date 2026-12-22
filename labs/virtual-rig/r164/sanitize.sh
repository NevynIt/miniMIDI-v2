#!/usr/bin/env bash
source flags.sh
san=(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -O1 -g -no-pie)
g++ "${flags[@]}" "${san[@]}" -r "${src[@]}" -o build/san.o
for test in faults replay;do
 g++ "${flags[@]}" "${san[@]}" -DHOST reference/$test.cpp build/san.o -o build/$test-san
done
mkdir -p build/san
build/faults-san
(cd build/san; ../replay-san ../../reference/Crossing.mmp 127)
for f in events.bin take.pcm After.mmp;do cmp build/$f build/san/$f;done
