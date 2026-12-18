#include <initializer_list>
#include "pico/stdlib.h"
#include "core.hpp"
#include <cstdio>
extern "C" const char *simulate(const char *);
int main() {
    stdio_init_all();
    hub::Line input;
    bool connected = false;
    while (true) {
        if (!stdio_usb_connected()) {
            connected = false;
            sleep_ms(25);
            continue;
        }
        if (!connected) {
            connected = true;
            input.clear();
            puts("Probe Hub | three simulated Picos | USB only");
            for (auto line : {"SELECT 1", "CONNECT", "QUEUE", "HANDOFF", "SELECT 2",
                              "RELEASE FORCE", "SELECT 2", "STATUS", "DESELECT"})
                printf("> %s  %s\n", line, simulate(line));
            puts("Try SELECT 3 then CONNECT, QUEUE, FINISH or RELEASE FORCE");
        }
        int ch = getchar_timeout_us(1000);
        if (ch >= 0 && input.feed(ch == '\r' ? '\n' : char(ch))) {
            if (input.invalid || input.n)
                puts(simulate(input.text));
            input.clear();
        }
    }
}
