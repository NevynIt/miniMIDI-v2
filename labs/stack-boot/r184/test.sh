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
build/hub
bash emu.sh ws177
cd ../..
python3 audit.py
cd /mnt/data/Crossing-1.5/R178
python3 native.py
./small
./packtest ../R179/CROSS15.BIN
