# Source from the recipe with arch set to armhf or arm64.
z=${ZERO_WORK:-/mnt/data/zero-work}
export PATH="$z/cross/usr/bin:$PATH"
export LD_LIBRARY_PATH="$z/cross/usr/lib/x86_64-linux-gnu"
if [[ $arch == armhf ]]; then
    target=arm-linux-gnueabihf
    flags=(-B"$z/crt/" -march=armv6 -marm -mfpu=vfp -mfloat-abi=hard)
    qemu=(qemu-arm -cpu arm1176 -L "$z/pi")
else
    target=aarch64-linux-gnu
    flags=(-mcpu=cortex-a53)
    qemu=(qemu-aarch64 -cpu cortex-a53 -L "$z/cross/usr/aarch64-linux-gnu")
fi
cc=("$target-g++-12" --sysroot="$z/cross" "${flags[@]}" -Os -fno-exceptions -fno-rtti
    -std=c++20 -Wall -Wextra -Werror -I"$base/runtime" -I"$base/runtime/vendor/r160" -I"$hat")
