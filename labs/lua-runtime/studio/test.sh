#!/bin/bash
# Host tests use the same Duet runtime as Ensemble, with local mock board callbacks.
set -eu
mkdir -p build-studio
cmake -G Ninja -S tide -B build-studio -DCMAKE_BUILD_TYPE=Release
cmake --build build-studio --target mm -j 6
python3 studio/inject.py
c++ -std=c++20 -O2 -Wall -Wextra -DMM_LUA=1 -DMM_DSP=0 -Istudio -Iinclude -Ibuild-studio/lua-5.4.8/src build-studio/runtime.cpp studio/test.cpp build-studio/libmm.a build-studio/libupstream.a -o build-studio/test
build-studio/test
