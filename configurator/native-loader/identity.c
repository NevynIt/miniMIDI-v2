// Reuse H28's RAM-only USB identity reader. No program or erase commands.
#include "hardware/sync.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include <stdio.h>
char uid[17];
#if PICO_RP2040 && PICO_NO_FLASH
#include "hardware/structs/ioqspi.h"
#include "hardware/structs/ssi.h"
// RP2040 no_flash SDK returns EE bytes. Read only the 4Bh UID before USB
// starts. The 13 response bytes fit in the 16-entry SSI FIFO.
void identify(void) {
    rom_connect_internal_flash();
    rom_flash_exit_xip();
    volatile uint32_t *cs = &io_qspi_hw->io[1].ctrl;
    hw_write_masked(cs, GPIO_OVERRIDE_LOW << IO_QSPI_GPIO_QSPI_SS_CTRL_OUTOVER_LSB,
                    IO_QSPI_GPIO_QSPI_SS_CTRL_OUTOVER_BITS);
    for (int i = 0; i < 13; i++)
        ssi_hw->dr0 = i ? 0 : 0x4b;
    uint32_t start = time_us_32();
    while (ssi_hw->rxflr < 13 && time_us_32() - start < 10000) {
    }
    if (ssi_hw->rxflr == 13) {
        for (int i = 0; i < 5; i++)
            (void)ssi_hw->dr0;
        for (int i = 0; i < 8; i++) {
            unsigned byte = ssi_hw->dr0 & 255;
            uid[2 * i] = "0123456789ABCDEF"[byte >> 4];
            uid[2 * i + 1] = "0123456789ABCDEF"[byte & 15];
        }
    }
    hw_write_masked(cs, GPIO_OVERRIDE_HIGH << IO_QSPI_GPIO_QSPI_SS_CTRL_OUTOVER_LSB,
                    IO_QSPI_GPIO_QSPI_SS_CTRL_OUTOVER_BITS);
    rom_flash_flush_cache();
    rom_flash_enter_cmd_xip();
}
void __wrap_pico_get_unique_board_id_string(char *out, uint len) {
    if (len)
        snprintf(out, len, "%s", uid);
}

#else
void identify(void) { pico_get_unique_board_id_string(uid, sizeof uid); }
#endif
