#pragma once
#include "oled.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <string>

// Host-only wire model. Commit bytes on ACK and STOP, never by peeking
// at the renderer. A failed transfer can leave the old screen visible.
namespace model {
using namespace r113;
using Frame = std::array<uint8_t, 1024>;
struct Wire {
    enum Fault { None, Absent, Stuck, ResetStuck, Full };
    Fault fault = None, pendingFault = None;
    uint64_t now = 0, due = 0, last = 0, wire = 0;
    unsigned resets = 0, releases = 0, transfers = 0, maxFIFO = 0;
    unsigned column = 0, page = 0, len = 0;
    uint8_t fifo[16]{};
    bool busy = false, lit = false, readyOnce = false;
    Frame ram{};

    void reset() {
        ++resets;
        readyOnce = false;
        assert(!busy);
    }
    bool ready() {
        if (fault == ResetStuck)
            return false;
        if (!readyOnce) {
            readyOnce = true;
            return false;
        }
        return true;
    }
    void release() {
        ++releases;
        busy = false;
    }
    bool submit(uint8_t ctrl, const uint8_t *p, unsigned n) {
        assert(!busy && n >= 1 && n <= 15 && (!transfers || now - last >= Screen::gap_us));
        if (fault == Full)
            return false;
        ++transfers;
        last = now;
        len = n + 1;
        maxFIFO = std::max(maxFIFO, len);
        fifo[0] = ctrl;
        std::memcpy(fifo + 1, p, n);
        pendingFault = fault;
        busy = true;
        // Nine clocks per address, control or payload byte plus 20 us
        // for start and stop. A missing device NACKs the address.
        unsigned us = 20 + 90 * (fault == Absent ? 1 : len + 1);
        wire += us;
        due = now + us;
        return true;
    }
    Result result() {
        assert(busy);
        if (now < due || pendingFault == Stuck)
            return Result::Busy;
        busy = false;
        if (pendingFault == Absent)
            return Result::Failed;
        if (fifo[0] == 0x40) {
            assert(page < 8 && column + len - 1 <= 128);
            for (unsigned i = 1; i < len; ++i)
                ram[page * 128 + column++] = fifo[i];
        } else {
            assert(fifo[0] == 0);
            switch (fifo[1]) {
            case 0xae:
                lit = false;
                break;
            case 0xa1:
                assert(len == 13);
                break;
            case 0xaf:
                lit = true;
                break;
            case 0x21:
                assert(len == 7 && fifo[2] == 0 && fifo[3] == 127 && fifo[4] == 0x22 && fifo[5] == fifo[6]);
                column = 0;
                page = fifo[5];
                break;
            default:
                assert(false);
            }
        }
        return Result::Done;
    }
};
struct Device {
    Screen screen;
    Wire bus;
    void poll(uint64_t at, const View &v, bool enabled = true) {
        const unsigned before = bus.transfers;
        bus.now = at;
        screen.poll(bus, uint32_t(at), v, enabled);
        assert(bus.transfers - before <= 1);
    }
    void matches(const View &v) const {
        assert(screen.settled() && bus.lit);
        Frame ref{};
        for (unsigned page = 0; page < 8; ++page)
            draw::Row{ref.data() + 128 * page}.paint(v, page);
        assert(bus.ram == ref);
    }
    void save(const std::string &path) const {
        assert(screen.settled() && bus.lit);
        auto f = std::fopen(path.c_str(), "wb");
        assert(f && std::fwrite(bus.ram.data(), 1, bus.ram.size(), f) == bus.ram.size());
        std::fclose(f);
    }
};
} // namespace model
