#include "hardware/clocks.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "usb.hpp"
#ifdef R02_BENCH
void bench();
#else
// The stock-board version uses only native USB. The simulated peers use the
// very same lanes and instruments as the bench, paced by one USB consumer.
static mm::Rig rig;
static void demo() {
    usb::start();
    bool playing = false;
    for (;;) {
        usb::service();
        if (!usb::streaming) {
            playing = false;
            continue;
        }
        if (!playing) {
            rig.reset(mm::DefaultLead);
            usb::reset();
            playing = true;
        }
        if (usb::track.size() < 256) {
            if (rig.slot == mm::Slots)
                rig.reset(mm::DefaultLead);
            rig.step(usb::track.output());
            usb::track.publish();
        }
    }
}
#endif
int main() {
#ifdef R02_BENCH
    set_sys_clock_khz(120000, true);
#endif
    pico_get_unique_board_id_string(usb::serial, sizeof usb::serial);
#ifdef R02_BENCH
    bench();
#else
    demo();
#endif
}
