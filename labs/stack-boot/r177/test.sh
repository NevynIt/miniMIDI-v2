set -eo pipefail
cd build/work
mkdir -p build/format
cp build/rp/{ff.c,ff.h,diskio.h,ffconf.h} build/format
sed -i 's/^#define FF_USE_MKFS.*/#define FF_USE_MKFS 1/' build/format/ffconf.h
gcc -O2 -c build/format/ff.c -o build/fat.o
c=inputs/common
u=$c/runtime
inc=(-std=c++20 -O2 -Wall -Wextra -I. -Ibuild/rp -Ibuild/rp/build/inputs -Ibuild/rp/build/inputs/r112 -I$u -I$u/vendor/r160 -I$c/reference -DR163_BOARD=1)
python3 harness.py
g++ "${inc[@]}" -r -nostdlib "$u"/*.cpp "$u"/vendor/r159/engine.cpp "$u"/vendor/r160/src/*.cpp -o build/player.o
g++ "${inc[@]}" -DHOST build/cross.cpp build/player.o -o build/cross
mkdir -p build/test/{build,reference}
cp "$c"/reference/{actions.inc,Crossing.mmp,Wood.wav,Dusk.wav} build/test/reference/
cp "$c/bin/check.wasm" build/test/build/
(cd build/test; ../cross reference/Crossing.mmp 48; cp After.mmp take.pcm events.bin build/; sha256sum -c ../../inputs/common/results/baseline.sha256; node ../../inputs/common/wasm.cjs; ../cross build/Return.mmp)
g++ "${inc[@]}" -Ibuild/format ../../hub.cpp build/player.o build/fat.o -o build/hub
build/hub
g++ -std=c++20 -Ibuild/rp/build/inputs/r112 ../../queue.cpp -o build/queue
build/queue
bash emu.sh ws177
cd ../..
python3 audit.py
