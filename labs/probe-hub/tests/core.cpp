#include "core.hpp"
#include "pins.h"
#include "probe.h"
#include <fstream>
#include <vector>
#include <cassert>
#include <string>
#include <iostream>
using namespace hub;
struct Fake : Device {
    bool wait = false;
    unsigned resets[4]{};
    unsigned stops = 0;
    void release() override { ++stops; }
    bool reset(unsigned n, bool) override {
        ++resets[n];
        return n != 3;
    }
    bool pending() const override { return wait; }
    unsigned now() const override { return 100; }
    bool uart(unsigned n, bool on) override {
        ports[n - 1].enabled = on;
        return true;
    }
    void resources(char *, size_t) const override {}
};
// Exercise the real validation and session logic with OpenOCD's stock requests.
// Replace just the PIO/DAP backend. No debug data from a target is needed.
unsigned dap_execute(Hub &, Packet &, uint8_t *);
static unsigned routed = 0, executed = 0;
void swd_setup() {}
void swd_release() { routed = 0; }
void swd_start(unsigned s) { routed = s; }
bool swd_reset(unsigned, bool) { return false; }
unsigned swd_command(const uint8_t *b, uint8_t *out) {
    ++executed;
    assert(routed == 1);
    out[0] = b[0];
    out[1] = b[0] == 2;
    return 2;
}

void replay() {
    std::ifstream input("tests/openocd.hex");
    std::string hex;
    std::vector<std::vector<uint8_t>> trace;
    while (input >> hex) {
        assert(!(hex.size() % 2) && hex.size() <= 128);
        std::vector<uint8_t> v;
        for (size_t i = 0; i < hex.size(); i += 2)
            v.push_back(std::stoul(hex.substr(i, 2), nullptr, 16));
        trace.push_back(v);
    }
    assert(trace.size() == 126);
    for (size_t cut = 0; cut <= trace.size(); ++cut) {
        Fake f;
        Hub h(f);
        char text[448];
        uint8_t reply[64]{};
        h.command("SELECT 1", text, sizeof text);
        for (size_t i = 0; i < trace.size(); ++i) {
            Packet p;
            const auto &v = trace[i];
            assert(h.enqueue(v.data(), v.size(), h.epoch) && h.pop(p));
            if (i == cut) {
                unsigned prior = executed;
                h.command("RELEASE FORCE", text, sizeof text);
                h.command("SELECT 2", text, sizeof text);
                assert(h.slot == 2 && !dap_execute(h, p, reply));
                assert(!h.enqueue(v.data(), v.size(), p.epoch));
                assert(prior == executed);
                break;
            }
            assert(dap_execute(h, p, reply) && !h.rejects && !h.faults);
        }
        assert(!h.active);
    }
    std::cout << "126 stock OpenOCD requests replayed, stale packets refused at every cut\n";
}

int main() {
    replay();
    Fake f;
    Hub h(f);
    auto cmd = [&](const char *l, const char *want) {
        char out[448]{};
        h.command(l, out, sizeof out);
        if (std::string(out).find(want) != 0) {
            std::cerr << l << " -> " << out << " wanted " << want << "\n";
            abort();
        }
    };
    cmd("HELP", "OK HELP");
    cmd("VERSION", "OK VERSION");
    cmd("SELFTEST", "OK SELFTEST");
    cmd("INFO", "OK INFO");
    cmd("STATUS", "OK STATUS slot=0");
    cmd("LOG", "OK LOG");
#ifdef HUB_BENCH
    cmd("SELFTEST", "OK SELFTEST pins=12 queue=ok state=ok");
    cmd("PINS 1", "OK PINS slot=1 swclk=26 swdio=27 tx=28 rx=29 run=255 run_enabled=0 uart=pio");
    cmd("PINS 2", "OK PINS slot=2 swclk=3 swdio=2 tx=0 rx=1 run=255 run_enabled=0 uart=uart0");
    cmd("PINS 3", "OK PINS slot=3 swclk=6 swdio=7 tx=4 rx=5 run=255 run_enabled=0 uart=uart1");
    assert(swd_mask(pins[1]) == (BIT_PIN(3) | BIT_PIN(2)));
    for (auto swd : pins)
        for (auto serial : pins)
            assert(!(swd_mask(swd) & (BIT_PIN(serial.tx) | BIT_PIN(serial.rx))));
#elif defined(HUB_SIDES)
    cmd("SELFTEST", "OK SELFTEST pins=12 queue=ok state=ok");
    cmd("PINS 1", "OK PINS slot=1 swclk=2 swdio=3 tx=4 rx=5 run=255 run_enabled=0 uart=uart1");
    cmd("PINS 2", "OK PINS slot=2 swclk=6 swdio=7 tx=0 rx=1 run=255 run_enabled=0 uart=uart0");
    cmd("PINS 3", "OK PINS slot=3 swclk=26 swdio=27 tx=28 rx=29 run=255 run_enabled=0 uart=pio");
#else
    cmd("PINS 1", "OK PINS slot=1 swclk=2 swdio=3 tx=4 rx=5 run=1 run_enabled=0 uart=uart1");
    cmd("PINS 2", "OK PINS slot=2 swclk=6 swdio=7 tx=12 rx=13 run=26 run_enabled=0 uart=uart0");
    cmd("PINS 3", "OK PINS slot=3 swclk=10 swdio=11 tx=8 rx=9 run=27 run_enabled=0 uart=pio");
#endif
    for (auto line :
         {"SELECT -1", "SELECT 4", "SELECT", "SELECT 2x", "RESET 23", "UART 1 ON NOW", "DESELECT "})
        cmd(line, "ERR");
    Line l;
    for (unsigned i = 0; i < 100; i++)
        assert(!l.feed('X'));
    assert(l.feed('\n') && l.invalid);
    l.clear();
    for (char c : std::string("SELECT 1\r\n"))
        if (l.feed(c))
            cmd(l.text, "OK SELECT slot=1");
    assert(h.slot == 1);
    f.wait = true;
    cmd("SELECT 2", "ERR BUSY");
    cmd("BOOTSEL", "ERR BUSY");
    f.wait = false;
    cmd("RESET 2", "ERR BUSY");
    h.active = true;
    cmd("RESET 1", "ERR BUSY");
    cmd("SELECT 1", "ERR BUSY");
    cmd("DESELECT", "ERR BUSY");
    cmd("RELEASE FORCE", "OK RELEASE");
    cmd("UART 1 ON", "OK UART");
    for (int i = 0; i < 10000; i++) {
        cmd("SELECT 1", "OK SELECT");
        uint8_t defer[] = {0x7e, 1, 0x0a}, finish[] = {0x7f, 0};
        unsigned old = h.epoch;
        Packet p;
        assert(h.enqueue(defer, sizeof defer, old));
        assert(!h.pop(p));
        cmd("SELECT 2", "ERR BUSY");
        assert(h.enqueue(finish, sizeof finish, old) && h.pop(p) && h.current(p));
        if (i % 2)
            cmd("RELEASE FORCE", "OK RELEASE");
        else
            h.lost();
        cmd("SELECT 2", "OK SELECT");
        assert(!h.current(p));
        assert(!h.enqueue(defer, sizeof defer, old) && !h.pop(p));
        assert(h.slot == 2 && !h.active);
    }
    cmd("RESET 2", "OK RESET slot=2 via=SWD");
    cmd("DESELECT", "OK DESELECT");
    cmd("RESET 3", "ERR NO_TARGET");
    assert(f.resets[2] == 1 && !f.resets[1]);
    cmd("BOOTSEL", "OK BOOTSEL");
    cmd("SELECT 1", "ERR RESTARTING");
    assert(h.action == Action::bootsel);
    h.lost();
    assert(h.action == Action::none && !h.slot && !f.ports[0].enabled);
    cmd("REBOOT", "OK REBOOT");
    std::cout << "10000 interrupted queue transitions passed\n";
}
