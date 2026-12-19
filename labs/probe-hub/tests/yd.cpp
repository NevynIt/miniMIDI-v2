#include "yd_bench.hpp"
#include "yd_console.hpp"
#include <cassert>
#include <initializer_list>

static void check_console() {
    using yd::Command;
    yd::Console port;
    auto send = [&](const char *bytes) {
        while (*bytes) {
            Command cmd = port.push(*bytes++);
            if (!*bytes)
                return cmd;
            assert(cmd == Command::none);
        }
        return Command::none;
    };
    assert(send("?") == Command::identity);
    assert(send("id\r") == Command::identity);
    assert(send("\nhelp\n") == Command::help);
    assert(send("reboo") == Command::none);
    assert(send("t\n") == Command::reboot);
    assert(send("restart\r") == Command::reboot);
    assert(send("\nbootsel\r") == Command::bootsel);
    assert(send("\n") == Command::none);
    for (auto line : {"preboot\n", "bootsel!\n", "boot\rsel\n", "reboot \r",
                      "0123456789bootsel\n", "rebo\245ot\n"})
        assert(send(line) == Command::none);
    assert(send("reboot") == Command::none);
    assert(port.push(0) == Command::none);
    assert(port.push('\n') == Command::none);
    assert(send("?") == Command::identity);
    for (auto line : {"panel", "tagB", "tagMIDI", "ledR00", "ledG23", "ledB12", "grid", "frame", "clear"}) {
        assert(send(line) == Command::none);
#ifdef HUB_PANEL
        assert(port.push('\n') == Command::panel);
        assert(!strcmp(port.request(), line));
#else
        assert(port.push('\n') == Command::none);
#endif
    }
    for (auto line : {"apc", "devices", "padR00", "padG07", "padB39", "padOff"}) {
        assert(send(line) == Command::none);
#ifdef HUB_WORKBENCH
        assert(port.push('\n') == Command::apc);
        assert(!strcmp(port.request(), line));
#else
        assert(port.push('\n') == Command::none);
#endif
    }
    for (auto line : {"padG40\n", "padY32\n", "padOff0\n", "padR-1\n", "Xpads\n", "devices1\n"})
        assert(send(line) == Command::none);
    for (auto line : {"tag\n", "tagboot\n", "tag12345\n", "ledB24\n", "ledX11\n", "ledG-1\n",
                      "ledG99\n", "ledR3Z\n", "ledG00!\n", "led\n", "tagA-\n"})
        assert(send(line) == Command::none);
}

int main() {
    check_console();
    using namespace yd;
    // Unrelated pins may be noisy. An unstable strap must not select a driver.
    for (unsigned first = 0; first < 4; ++first) {
        for (unsigned second = 0; second < 4; ++second) {
            uint8_t code = identify(first << 26, (second << 26) | ~(3u << 26));
            assert(code == (first == second ? first : 3));
        }
    }
    const Role &a = roles[0], &b = roles[2], &c = roles[1], &idle = roles[3];
    assert(a.name == 'A' && a.native == Usb::device && a.controller && a.pio_host && a.storage &&
           a.mic && a.amp && !a.display && !a.pixels && !a.address && a.tx_lane == 0);
    assert(b.name == 'B' && b.native == Usb::device && !b.controller && !b.pio_host && !b.storage &&
           b.mic && !b.amp && b.display && b.pixels && b.address == 0x31 && b.tx_lane == 1);
    assert(c.name == 'C' && c.native == Usb::host && !c.controller && !c.pio_host && !c.storage &&
           !c.mic && c.amp && !c.display && !c.pixels && c.address == 0x32 && c.tx_lane == 2);
    assert(idle.name == '-' && idle.native == Usb::off && !idle.controller && !idle.pio_host &&
           !idle.storage && !idle.mic && !idle.amp && !idle.display && !idle.pixels &&
           !idle.address && idle.tx_lane == UINT8_MAX);
}
