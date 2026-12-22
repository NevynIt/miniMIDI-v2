#pragma once
namespace yd {
constexpr unsigned pixel = 14, display_sda = 36, display_scl = 37;
}
#define HUB_REV "R95"
#include "../src/panel.hpp"
#undef HUB_REV

namespace visual {
enum State { idle, screen, green, blue };
static State state;
static uint32_t since;
static void mark(State s) {
    state = s;
    since = time_us_32();
}
static void stop() {
    if (state == screen) {
        bool ok = panel::blank();
        reply(ok ? "OLED off" : "OLED blank error");
    } else if (state != idle) {
        panel::light(-1, 'G', 0);
        reply("PIXEL off");
    }
    mark(idle);
}
static void poll() {
    if (state == idle || time_us_32() - since < 3000000)
        return;
    if (state == green) {
        panel::light(9, 'B', 2);
        mark(blue);
        reply("PIXEL p=9 B=2");
    } else
        stop();
}
static void start(bool display) {
    if (display) {
        bool ok = panel::display("id A95");
        mark(screen);
        reply(!ok ? "OLED error" : panel::address == 0x3c ? "OLED A95 3c" : "OLED A95 3d");
        if (!ok)
            stop();
    } else {
        panel::light(-1, 'G', 0);
        panel::light(1, 'G', 2);
        mark(green);
        reply("PIXEL p=1 G=2");
    }
}
} // namespace visual
