#!/usr/bin/env bash
source flags.sh
g++ "${flags[@]}" -Os -r "${src[@]}" -o build/mm164.o
g++ "${flags[@]}" -Os reference/make.cpp build/mm164.o -o build/fixture
(cd reference; ../build/fixture)
g++ "${flags[@]}" -Os -DHOST reference/replay.cpp build/mm164.o -o build/check
(cd build; ./check ../reference/Crossing.mmp 48)
g++ "${flags[@]}" -Os reference/faults.cpp build/mm164.o -o build/faults
build/faults
