// R122 finite digital fixture. Only the R120 bus configures GPIO.
// No local audio, external memory, host stack, SD, UART or worker changes.
#include "pico.hpp"
#include "hardware/watchdog.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "ids.hpp"
#ifdef R143_PANEL
#include "hardware/structs/io_bank0.h"
// R109 idle witness. Read output enables without changing muxes or pulls.
static unsigned outputs() {
    unsigned mask = 0;
    for (unsigned gp = 2; gp <= 22; ++gp)
        if (io_bank0_hw->io[gp].status & IO_BANK0_GPIO0_STATUS_OETOPAD_BITS)
            mask |= 1u << gp;
    return mask;
}
#endif
#include "firmware.hpp"
static char uid[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];

int main() {
    if (watchdog_enable_caused_reboot())
        reset_usb_boot(0, 0);
    set_sys_clock_khz(120000, true);
    watchdog_enable(4000, true);
    pico_get_unique_board_id_string(uid, sizeof uid);
    identity = uid;
#ifdef R143_PANEL
    // R109, GP5 return at rising + 4 ticks on Alpha only.
    ready = !strcmp(uid, ids[R127_ROLE]) && !outputs() && bus.init(R127_ROLE == 0);
#else
    ready = !strcmp(uid, ids[R127_ROLE]) && bus.init();
#endif
    tusb_rhport_init_t dev{TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
    if (!tusb_init(0, &dev))
        reset_usb_boot(0, 0);
    for (;;) {
        watchdog_update();
        service();
    }
}
