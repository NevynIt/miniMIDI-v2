set -eu
cd "$(dirname "$0")"
mkdir -p build
arm-none-eabi-gcc -mthumb -mcpu=cortex-m33 -Os -Wall -ffreestanding -fstack-usage -nostdlib -Wl,-Ttext=0x2007f310,-e,start schedule.c -o build/load.elf
arm-none-eabi-objcopy -O binary build/load.elf build/load.bin
arm-none-eabi-nm build/load.elf
wc -c build/load.bin
