# Sourced by lab trials from labs/dsp-vm. Set b to the isolated build directory.
u="$b/full/labs/usb-descriptors"
require_running() { test ! -e /tmp/minimidi-watch-20261219/STOP; test ! -L /tmp/minimidi-watch-20261219/STOP; }
require_running
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
mkdir -p "$b"/{full,results}
build_studio_image() {
    local board dir
    for board in pico2 pico; do
        require_running
        dir="$u/build/$board"
        cmake -G Ninja -S "$u/firmware" -B "$dir" -DPICO_BOARD="$board" -DCMAKE_BUILD_TYPE=Release \
            -DMM_ENGINE="$u/studio" -DMM_DUET=ON -DMM_ENSEMBLE=ON -DMM_STUDIO=ON \
            -DPICO_NO_PICOTOOL=1 -DFETCHCONTENT_FULLY_DISCONNECTED=ON >> "$b/$1.log" 2>&1
        cmake --build "$dir" --target mm_usb.elf --parallel 4 >> "$b/$1.log" 2>&1
        arm-none-eabi-size "$dir"/mm_usb.elf
        arm-none-eabi-nm -n -S "$dir"/mm_usb.elf > "$b/$board-$1.nm"
        cp "$dir/mm_usb.elf.map" "$b/$board-$1.map"
    done
}
build_stock_studio() {
    git -C ../.. archive 68a258cb8d291e708386e02ea72895a77140dd26 LICENSE labs/usb-descriptors | tar xm -C "$b/full"
    PATH="$(dirname "$(type -P cmake)"):$PATH" make -C "$u" studio-pack > "$b/pack.log" 2>&1
    build_studio_image stock
}
