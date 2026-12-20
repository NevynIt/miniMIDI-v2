#pragma once
// pico_cmake_set PICO_PLATFORM=rp2350
// Isolated QFN80 device. No assumptions about the PCB, pins or PSRAM.
#define PICO_RP2350A 0
#define PICO_BOOT_STAGE2_CHOOSE_GENERIC_03H 1
#define PICO_EMBED_XIP_SETUP 0
// pico_cmake_set_default PICO_FLASH_SIZE_BYTES = (16 * 1024 * 1024)
#ifndef PICO_FLASH_SIZE_BYTES
#define PICO_FLASH_SIZE_BYTES (16 * 1024 * 1024)
#endif
// pico_cmake_set_default PICO_RP2350_A2_SUPPORTED = 1
#define PICO_RP2350_A2_SUPPORTED 1
