#pragma once
// R109 load option for the installed R104 worker. Never enabled on boot.
// Alpha only. Foreground one poll at a time, outside the TDM callback.
#include "bus.hpp"
namespace r120::fixture {
struct Load {
    halo::Bus bus{};
    halo::Client client{};
    uint32_t epoch = 0, next = 0, calls = 0, ok = 0, failures = 0, worst = 0;
    bool enabled = false;
    void begin(uint32_t run) {
        *this = {};
        epoch = run;
        bus.begin();
        enabled = true;
    }
    void end() {
        if (!enabled)
            return;
        enabled = false;
        client.disconnect();
        i2c_deinit(i2c1);
        for (unsigned gp : {2u, 3u}) {
            gpio_init(gp);
            gpio_disable_pulls(gp);
        }
    }
    void poll(uint32_t k, uint32_t total) {
        if (!enabled)
            return;
        const uint32_t start = time_us_32();
        if (bus.busy()) {
            auto result = bus.poll();
            if (!bus.busy()) {
                bool accepted = false;
                if (result == halo::Bus::Done) {
                    if (!client.boot)
                        accepted = client.bind(bus.rx);
                    else {
                        halo::Packet answer{};
                        accepted = client.receive(bus.rx, k * 48) == halo::Accepted &&
                                   client.take(answer, k * 48);
                    }
                }
                if (accepted)
                    ++ok;
                else {
                    ++failures;
                    client.disconnect();
                }
            }
        } else if (k >= next && k + 40 < total) {
            // One fresh numbered stress query per 32 ms, no playback.
            if (!client.boot)
                bus.start(client.hello(epoch));
            else {
                halo::Note notes[] = {{uint8_t(60 + (calls % 5)), 96, 0, 0}, {67, 80, 0, 0}};
                if (client.request(epoch, 1, calls + 1, (k + 64) * 48, notes, 2))
                    bus.start(client.query);
            }
            ++calls;
            next = k + 32;
        }
        const uint32_t elapsed = time_us_32() - start;
        if (elapsed > worst)
            worst = elapsed;
    }
};
} // namespace r120::fixture
