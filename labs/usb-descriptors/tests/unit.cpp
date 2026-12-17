#include "profile.hpp"
#include "audio.hpp"
#include "command.hpp"
#include <cassert>
#include <iostream>
#include <cmath>
#include <limits>
using namespace mm;
static void profiles() {
    Profile p;
    auto im = generate(p);
    auto eps = endpoints(im.config);
    assert(im.config.size() == 503 && im.audio_len == 209);
    assert(eps.size() == 10 && eps[0].address == 129 && eps[0].bytes == 392);
    assert(eps[1].address == 2 && eps[2].address == 130 && eps[2].attributes == 17);
    assert(eps[8].address == msc_out && eps[9].address == (msc_out | 128));
    assert(inspect(p, im).empty());
    assert(budget(4).dpram == 2176 && budget(4).periodic_ns == 655393);
    for (unsigned count = 0; count <= 7; ++count) {
        Profile test;
        test.names.clear();
        for (unsigned i = 0; i < count; ++i)
            test.names.push_back("Port " + std::to_string(i + 1));
        auto usb = generate(test);
        if (!count || count > 6) {
            assert(!inspect(test, usb).empty() && header(test).empty());
            continue;
        }
        assert(inspect(test, usb).empty() && usb.strings.size() == count + 10);
        assert(usb.config.size() == 375 + count * 32);
        unsigned lists = 0, jacks = 0;
        bool midi = false;
        for (size_t i = 0; i < usb.config.size(); i += usb.config[i]) {
            const uint8_t* d = usb.config.data() + i;
            if (d[1] == 4) {
                midi = d[2] == 6;
                if (d[2] == 7)
                    assert(d[8] == 9 + count && usb.strings[d[8]] == "mM_Test");
            }
            if (!midi)
                continue;
            if (d[1] == 36 && d[2] == 1)
                assert(d[5] + 256u * d[6] == 33 + 32 * count);
            if (d[1] == 36 && (d[2] == 2 || d[2] == 3)) {
                assert(d[4] == jacks + 1 && d[d[0] - 1] == 9 + jacks / 4);
                ++jacks;
            }
            if (d[1] == 37) {
                assert(d[0] == 4 + count && d[3] == count);
                for (unsigned n = 0; n < count; ++n)
                    assert(d[4 + n] == 1 + 4 * n + 2 * lists);
                ++lists;
            }
        }
        assert(lists == 2 && jacks == 4 * count);
    }
    // Historical mismatch between the raw MSC address and emitted enum.
    auto bad = im;
    bad.config[bad.config.size() - 12] = 7;
    assert(inspect(p, bad).front().find("MSC OUT") != std::string::npos);
    for (size_t i = 0; i < im.config.size(); ++i) {
        bad = im;
        bad.config[i] ^= 1;
        assert(!inspect(p, bad).empty());
        bad = im;
        bad.config.resize(i);
        (void)endpoints(bad.config);
        assert(!inspect(p, bad).empty());
    }
    for (int n : {0, 1, 3, 5, 6, 8, 100, -1}) {
        p.channels = n;
        assert(header(p).empty());
    }
    assert(budget(6).peak == 588 && budget(6).periodic_ns > 900000 && budget(6).dpram < 4096);
    p.channels = 2;
    assert(!header(p).empty());
    p.names[1] = p.names[0];
    assert(header(p).empty());
    p = Profile{};
    for (auto invalid : {"", "  ", "A\nB", "12345678901234567890123456789012", "é"}) {
        p.product = invalid;
        assert(header(p).empty());
    }
}
static void ring() {
    Ring<int, 8> q;
    q.head = q.tail = std::numeric_limits<uint32_t>::max() - 3;
    int data[] = {0, 1, 2, 3, 4, 5, 6, 7}, out[8];
    assert(q.push(data, 8) && !q.push(data, 1));
    assert(q.pop(out, 6) && !q.pop(out, 3));
    assert(q.size() == 2);
    assert(q.push(data, 6) && q.pop(out, 8));
    for (int i = 0; i < 8; i++)
        assert(out[i] == ((i + 6) % 8));
    q.push(data, 5);
    q.discard();
    assert(!q.size());
}
static void timing() {
    for (double ppm : {-500., -100., 0., 100., 500.}) {
        mm::Clock tx, rx;
        const double interval = 1000 + ppm / 1000;
        uint32_t base = UINT32_MAX - 400000;
        uint64_t host = 0;
        long tx_total = 0, rx_total = 0;
        uint32_t rate = 48 << 16;
        for (int i = 0; i < 240000; ++i) {
            uint32_t now = base + uint32_t(i * interval) + i % 23;
            int sent = tx.capture_count(now);
            assert(sent >= 47 && sent <= 49);
            tx_total += sent;
            host += rate;
            int count = host >> 16;
            host &= 65535;
            rx_total += count;
            rate = rx.feedback(now, count);
            assert(count >= 47 && count <= 49);
            double ideal = (i + 1) * interval * 0.048;
            assert(std::abs(tx_total - ideal) < 5 && std::abs(rx_total - ideal) < 10);
        }
    }
}
static void console_commands() {
    unsigned values[3];
    assert(mm::match("tone 4 20000", "tone", values, 2));
    assert(values[0] == 4 && values[1] == 20000);
    assert(mm::match("load 200 900 1", "load", values, 3));
    assert(values[0] == 200 && values[1] == 900 && values[2] == 1);
    for (const char* line :
         {"tone 1", "tone 2 900 trailing", "tones 1 4", "tone 1 -10", "tone 0 3000000000000", "tone  30"})
        assert(!mm::match(line, "tone", values, 2));
}
int main() {
    console_commands();
    profiles();
    ring();
    timing();
    std::cout << "profile, descriptors, queues and clock drift passed\n";
}
