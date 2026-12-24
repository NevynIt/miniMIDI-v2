set -eu
cd "$(dirname "$0")"
unset CDC_ONLY
export SWAP=1
bash build.sh
bash test.sh
mkdir -p build/mock/hardware
touch build/mock/hardware/dma.h
gcc -O2 -Ibuild/mock -Ibuild/work/build/rp/build/inputs/r112 pio-test.c -o build/pio-test
build/pio-test
