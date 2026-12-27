set -eu
cd "$(dirname "$0")"
d=/mnt/data/Firmware/R281
mkdir -p build
for m in a c; do
 opts='-mcpu=cortex-m0plus'
 base=20018400
 if [ "$m" = a ]; then opts='-mcpu=cortex-m33 -DALPHA'; base=2007f320;fi
 arm-none-eabi-gcc -mthumb ${EXTRA:-} $opts -I$d -I$d/build -Wall -Os -fstack-usage -ffreestanding -nostdlib -Wl,-Ttext=0x$base,-e,start,-Map=build/$m.map ${SOURCE:-run.c} -o build/$m.elf
 arm-none-eabi-size build/$m.elf
 arm-none-eabi-nm build/$m.elf|grep -E 'start|park'
 arm-none-eabi-objcopy -O binary build/$m.elf build/$m.bin
 wc -c build/$m.bin
done
