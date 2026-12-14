#ifndef _O001_YD_RP2040_4MB_H
#define _O001_YD_RP2040_4MB_H

// O001 USB/SWD lab profile, not a full board pinout.
pico_board_cmake_set(PICO_PLATFORM, rp2040)
pico_board_cmake_set_default(PICO_FLASH_SIZE_BYTES, (4 * 1024 * 1024))
#ifndef PICO_FLASH_SIZE_BYTES
#define PICO_FLASH_SIZE_BYTES (4 * 1024 * 1024)
#endif

// Standard 0x03 SPI reads; no assumption about the part's quad-enable bits.
#define PICO_BOOT_STAGE2_CHOOSE_GENERIC_03H 1
#ifndef PICO_FLASH_SPI_CLKDIV
#define PICO_FLASH_SPI_CLKDIV 4
#endif

#endif
