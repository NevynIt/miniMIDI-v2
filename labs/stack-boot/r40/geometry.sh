set -eu
mkdir -p build
arm-none-eabi-gcc -Os -mcpu=cortex-m0plus -mthumb -nostdlib -T ../../probe-hub/host/agent.ld geometry.c -o build/geometry.elf
arm-none-eabi-objcopy -O binary build/geometry.elf build/geometry.bin
