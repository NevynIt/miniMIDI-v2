#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
arm-none-eabi-gcc -mcpu=cortex-m0plus -mthumb -Os -Wall -fno-delete-null-pointer-checks -ffreestanding -nostdlib -T host/agent.ld host/agent.c -o build/agent.elf
arm-none-eabi-objcopy -O binary build/agent.elf host/rp2040-agent.bin
