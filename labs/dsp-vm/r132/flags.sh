out=$PWD/build-r132
os=$out/labs/object-store
fat=$out/fat
export PICO_SDK_PATH=${PICO_SDK_PATH:-/opt/pico-sdk}
tls=$PICO_SDK_PATH/lib/mbedtls
inc=(-Ir132 -Ir35 -I"$out" -I"$fat" -I"$os"/{r65,r91} -I"$tls/include" -DR65_EXTENDED)
cpp=(-std=gnu++20 -O3 -ffunction-sections -fdata-sections -fno-unwind-tables -fno-exceptions -fno-rtti)
arm=(-mcpu=cortex-m33 -march=armv8-m.main+fp+dsp -mthumb -mfloat-abi=softfp -mcmse)
stop_check() {
  test ! -e /tmp/minimidi-watch-20261219/STOP && test ! -L /tmp/minimidi-watch-20261219/STOP || exit 99
}
