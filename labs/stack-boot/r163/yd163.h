#pragma once
// pico_cmake_set PICO_PLATFORM=rp2040
#define PICO_BOOT_STAGE2_CHOOSE_GENERIC_03H 1
#define PICO_FLASH_SPI_CLKDIV 4
// Deliberate 2 MiB application ceiling, including on larger YD variants.
#define PICO_FLASH_SIZE_BYTES (2 * 1024 * 1024)
#define PICO_RP2040_B0_SUPPORTED 0
