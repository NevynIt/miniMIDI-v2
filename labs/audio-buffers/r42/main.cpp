#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/watchdog.h"

int run_control();
int run_full();
int main() {
    watchdog_enable(1800, false);
    set_sys_clock_khz(120000, true);
    // One resident across the three boards and both trials. The four-byte
    // profile lives outside the executable and before the original v1 slot.
    switch (*reinterpret_cast<const uint32_t *>(XIP_BASE + 32764)) {
    case 0x42000001:
        return run_control();
    case 0x42000002:
        return run_full();
    default:
        while (true)
            watchdog_update();
    }
}
