set -eo pipefail
cd build/work
mkdir -p build/format
cp build/rp/{ff.c,ff.h,diskio.h,ffconf.h} build/format
sed -i 's/^#define FF_USE_MKFS.*/#define FF_USE_MKFS 1/' build/format/ffconf.h
gcc -O2 -c build/format/ff.c -o build/fat.o
c=inputs/common
u=$c/runtime
inc=(-DCROSSING_SMALL -DMM179_PAGES=2 -std=c++20 -O2 -Wall -Wextra -I. -Ibuild/rp -Ibuild/rp/build/inputs -Ibuild/rp/build/inputs/r112 -I$u -I$u/vendor/r160 -I$c/reference -DR163_BOARD=1)
g++ "${inc[@]}" -r -nostdlib "$u"/*.cpp "$u"/vendor/r159/engine.cpp "$u"/vendor/r160/src/*.cpp -o build/player.o
g++ "${inc[@]}" -Ibuild/format ../../hub.cpp build/player.o build/fat.o -o build/hub
gcc -O2 -r -nostdlib $(grep -oE "[^ ]+/luasrc/[a-z]+.c" CMakeLists.txt) -o build/lua.o
g++ "${inc[@]}" -Ibuild/format -Iluasrc ../../solo.cpp build/lua.o build/player.o build/fat.o -o build/solo
build/solo
build/solo 1 lua
for i in {1..16};do build/solo $i;done
build/hub
if [[ ${FULL:-} == 1 ]]; then build/hub bank; fi
if [[ ${FULL:-} == 1 ]]; then g++ "${inc[@]}" ../../effect.cpp build/player.o -o build/effect; build/effect; fi
if [[ ${FULL:-} == 1 ]]; then g++ "${inc[@]}" -Ibuild/format ../../duplex.cpp build/player.o build/fat.o -o build/duplex; build/duplex; fi
if [[ ${FULL:-} == 1 ]]; then g++ "${inc[@]}" -Ibuild/format ../../bridge-test.cpp build/player.o build/fat.o -o build/bridge-test; build/bridge-test; fi
if [[ ${FULL:-} == 1 ]]; then g++ "${inc[@]}" -Ibuild/format ../../panel-test.cpp build/player.o build/fat.o -o build/panel; build/panel; fi
for i in {1..16};do build/hub $i;done
g++ "${inc[@]}" ../../queue.cpp -o build/queue
build/queue
bash emu.sh ws177
cd ../..
python3 audit.py
