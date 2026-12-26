set -eu
cd "$(dirname "$0")"
mkdir -p build
if [ ! -e build/app/prepare.sh ];then cp -r "${BASE:-/mnt/data/Crossing-1.5/R177/base}" build/app;fi
cd build/app
sha256sum --quiet -c SHA256SUMS
bash prepare.sh
cd ../..
cp ../r177/*.{hpp,inc,c} .
bash integrate.sh
cd build/work
export PICO_SDK_PATH=/opt/pico-sdk SOURCE_DATE_EPOCH=1797897600
cmake -G Ninja -B fw -DPICO_BOARD=ws177 -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_FULLY_DISCONNECTED=ON >../cmake.log 2>&1
cmake --build fw -j6 >../link.log 2>&1
arm-none-eabi-size fw/crossing.elf
