// pico_cmake_set PICO_PLATFORM=rp2350
// Compile-only RP2350B profile. No optional memory or peripheral defaults.
#pragma once
#define PICO_RP2350A 0
#define PICO_DEFAULT_UART 0
#define PICO_DEFAULT_UART_TX_PIN 32
#define PICO_DEFAULT_UART_RX_PIN 33
#define PICO_FLASH_SIZE_BYTES (2 * 1024 * 1024)
#define PICO_BOOT_STAGE2_CHOOSE_GENERIC_03H 1
#define PICO_FLASH_SPI_CLKDIV 4
#define PICO_RP2350_A2_SUPPORTED 1
