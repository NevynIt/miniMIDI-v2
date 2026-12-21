#include "hooks.hpp"
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "hardware/watchdog.h"
#include "hardware/structs/watchdog.h"
#include "tusb.h"
#include <atomic>

namespace r88 {
namespace {
Mode current;
Line<768> line;
std::atomic<uint32_t> pulse{};
} // namespace
bool solo() {
    return current == Mode::Solo;
}
void boot() {
#ifdef R88_MIN
    current = Mode::Solo;
#elif defined(R88_BOTH)
    current = choose({watchdog_hw->scratch[0], watchdog_hw->scratch[1]},
                     watchdog_caused_reboot() && !watchdog_enable_caused_reboot());
#else
    current = Mode::Studio;
#endif
    watchdog_hw->scratch[0] = 0;
    watchdog_hw->scratch[1] = 0;
    watchdog_enable(6000, false);
}
void alive() {
    pulse = time_us_32();
}
void poll() {
    if (uint32_t(time_us_32() - pulse.load()) < 500000)
        watchdog_update();
}
bool command(const char* s) {
    auto cmd = parse(s, current, both);
    if (!cmd.reply)
        return false;
    tud_cdc_write_str(cmd.reply);
    tud_cdc_write_str("\n");
    tud_cdc_write_flush();
    if (cmd.action == Action::Solo || cmd.action == Action::Studio || cmd.action == Action::Restart ||
        cmd.action == Action::Rom) {
        // Drain the reply with the same bounded grace period used in R80.
        auto until = make_timeout_time_ms(100);
        while (!time_reached(until))
            tud_task_ext(0, false);
        tud_disconnect();
        busy_wait_ms(25);
        if (cmd.action == Action::Rom)
            reset_usb_boot(0, 0);
        if (cmd.action == Action::Solo) {
            watchdog_hw->scratch[1] = request.second;
            watchdog_hw->scratch[0] = request.first;
        }
        watchdog_reboot(0, 0, 1);
        for (;;)
            tight_loop_contents();
    }
    return true;
}
void receive(int c, void (*ordinary)(const char*)) {
    line.feed(c, [&](const char* s) {
        if (!command(s))
            ordinary(s);
        tud_cdc_write_flush();
    });
}
void detached(bool bus) {
    line.clear();
    if (!bus) {
        tud_cdc_read_flush();
        tud_cdc_write_clear();
    }
#if defined(R88_BOTH) || defined(R88_MIN)
    if (solo())
        disconnect(bus);
#endif
}
} // namespace r88
