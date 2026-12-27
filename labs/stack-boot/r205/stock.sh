set -eu
cd "$(dirname "$0")"
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk} R204=${R204:-/mnt/data/Firmware/R204}
for board in pico pico2;do
 b=build/$board
 mkdir -p "$b"
 cmake -B "$b" -G Ninja -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=MinSizeRel -DPICO_NO_PICOTOOL=1 -DFETCHCONTENT_FULLY_DISCONNECTED=ON >"$b/config.log" 2>&1
 cmake --build "$b" --target commission -j6 >"$b/link.log" 2>&1
 arm-none-eabi-size "$b/commission.elf"
 arm-none-eabi-nm "$b/commission.elf" >"$b/symbols"
 grep -q ' T b205_boot' "$b/symbols"
 if grep -Ei 'pulse213|run236|sched_run|tuh_msc|f_mount|Player|tud_audio' "$b/symbols";then exit 1;fi
done
