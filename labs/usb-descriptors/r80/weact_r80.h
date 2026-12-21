#pragma once
// pico_cmake_set PICO_PLATFORM=rp2350
// WeAct Studio RP2350B, QFN80, 16 MiB. No PSRAM or peripheral initialization.
#define PICO_RP2350A 0
#define PICO_BOOT_STAGE2_CHOOSE_GENERIC_03H 1
#define PICO_EMBED_XIP_SETUP 0
// pico_cmake_set_default PICO_FLASH_SIZE_BYTES = (16 * 1024 * 1024)
#ifndef PICO_FLASH_SIZE_BYTES
#define PICO_FLASH_SIZE_BYTES (16 * 1024 * 1024)
#endif
// pico_cmake_set_default PICO_RP2350_A2_SUPPORTED = 1
#define PICO_DEFAULT_UART 0
#define PICO_DEFAULT_UART_TX_PIN 32
#define PICO_DEFAULT_UART_RX_PIN 33
