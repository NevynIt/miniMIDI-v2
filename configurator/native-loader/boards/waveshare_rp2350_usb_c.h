#pragma once
// Waveshare RP2350-USB-C (34641). Same flash setup as the R177 board.
// Only the native connector is used by this USB Device receiver.
// Do not claim GP12/13 (PIO USB), GP16 (RGB), or Pico-specific power pins.
// pico_cmake_set PICO_PLATFORM=rp2350
#define WAVESHARE_RP2350_USB_C 1
#define PICO_RP2350A 1
#define PICO_BOOT_STAGE2_CHOOSE_GENERIC_03H 1
#define PICO_EMBED_XIP_SETUP 0
// pico_cmake_set_default PICO_FLASH_SIZE_BYTES = (2 * 1024 * 1024)
#ifndef PICO_FLASH_SIZE_BYTES
#define PICO_FLASH_SIZE_BYTES (2 * 1024 * 1024)
#endif
#if PICO_FLASH_SIZE_BYTES != (2 * 1024 * 1024)
#error "SKU 34641 requires a 2 MiB flash layout"
#endif
// pico_cmake_set_default PICO_RP2350_A2_SUPPORTED = 1
#define PICO_RP2350_A2_SUPPORTED 1
