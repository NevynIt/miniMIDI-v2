#pragma once
#include "router.hpp"
#include <algorithm>
// Adapted from NevynIt's GridPico 2fa0706, frontends/apc/apc_{protocol,patch}.c,
// api/patchbay_controls.h and platform/rp2040/router/firmware.c. MIT, see GRIDPICO-LICENSE.
namespace bridge {
struct Identity {
    uint16_t vid{}, pid{};
    unsigned path{};
    bool operator==(const Identity&) const = default;
};
struct Patchbay {
    // Slot 0 is always the APC keybed. Slots 1..5 are physical USB peers.
    struct Slot {
        Identity id{};
        Byte addr{}, routes{1};
        bool input{}, output{}, mute{};
        uint16_t channels[5]{};
    };
    Slot slots[6]{};
    bool managed{}, shift{}, audio{}, held[128]{};
    Byte visible[40]{}, sent[40]{};
    bool dirty = true;
    static bool model(Identity id) { return id.vid == 0x09e8 && id.pid == 0x004e; }
    static bool verified(Identity id, const Pair& p) {
        return model(id) && p.itf == 1 && p.in && p.out && p.rxCables == 2 && p.txCables == 2;
    }
    int find(Byte addr) const {
        for (int i = 0; i < 6; i++)
            if (addr && slots[i].addr == addr)
                return i;
        return -1;
    }
    int attach(Byte addr, Identity id, const Pair& p) {
        if (!p.in && !p.out)
            return -1;
        int n = -1;
        if (model(id)) {
            if (!verified(id, p) || slots[0].addr)
                return -1;
            n = 0;
            managed = true;
            std::fill_n(held, 128, false);
            shift = false;
            std::fill_n(sent, 40, 255);
        } else {
            for (int i = 1; i < 6; i++)
                if (!slots[i].addr && slots[i].id == id) {
                    n = i;
                    break;
                }
            if (n < 0)
                for (int i = 1; i < 6; i++)
                    if (!slots[i].addr && !slots[i].input && !slots[i].output) {
                        n = i;
                        break;
                    }
            if (n < 0)
                for (int i = 1; i < 6; i++)
                    if (!slots[i].addr) {
                        n = i;
                        break;
                    }
            if (n < 0)
                return -1;
        }
        auto& s = slots[n];
        if (s.id != id) {
            s = {};
            s.id = id;
            // A replacement on the same socket never inherits the old routes.
            if (n)
                for (auto& r : slots)
                    r.routes &= ~(1u << (n + 1));
        }
        s.addr = addr;
        s.input = p.in;
        s.output = p.out;
        dirty = true;
        return n;
    }
    bool enabled(int row, unsigned col) const {
        auto& s = slots[row];
        return s.addr && s.input && !s.mute && (s.routes & (1u << col));
    }
    bool available(int row, unsigned col) const {
        return col < 2 || (col < 7 && int(col) - 1 != row && slots[col - 1].output);
    }
    template <class Send> void release(std::span<Device> dev, int row, unsigned col, Send send) {
        if (col < 2) {
            send(col + 1, Packet{11, Byte(176 + row), 120, 0});
            return;
        }
        auto addr = slots[col - 1].addr;
        auto& channels = slots[row].channels[col - 2];
        if (addr)
            for (int ch = 0; ch < 16; ch++)
                if (channels & (1u << ch)) {
                    dev[addr].q.push({11, Byte(176 + ch), 64, 0});
                    dev[addr].q.push({11, Byte(176 + ch), 120, 0});
                }
        channels = 0;
    }
    template <class Send> void detach(std::span<Device> dev, Byte addr, Send send) {
        int row = find(addr);
        if (row < 0)
            return;
        if (managed)
            for (unsigned col = 0; col < 7; col++)
                if (enabled(row, col))
                    release(dev, row, col, send);
        if (row)
            for (auto& s : slots)
                s.channels[row - 1] = 0;
        slots[row].addr = 0;
        dirty = true;
    }
    template <class Send> void panel(std::span<Device> dev, Packet p, Send send) {
        if (p.status == 0xb0 && p.a >= 48 && p.a <= 55) {
            // Dedicated channel 15 on Duet port A, isolated from the musical routes.
            send(1, Packet{11, 0xbe, p.a, p.b});
            return;
        }
        if (p.status != 0x90 && p.status != 0x80)
            return;
        bool down = p.status == 0x90 && p.b;
        if (held[p.a] == down)
            return;
        held[p.a] = down;
        if (p.a == 0x62) {
            shift = down;
            dirty = true;
            return;
        }
        if (!down || p.a >= 40)
            return;
        int row = 4 - p.a / 8 + int(shift);
        unsigned col = p.a % 8;
        auto& s = slots[row];
        if (!s.input)
            return;
        if (col == 7) {
            if (!s.mute)
                for (unsigned k = 0; k < 7; k++)
                    if (enabled(row, k))
                        release(dev, row, k, send);
            s.mute = !s.mute;
        } else if (available(row, col)) {
            if (enabled(row, col))
                release(dev, row, col, send);
            s.routes ^= 1u << col;
        }
        dirty = true;
    }
    template <class Send> void receive(std::span<Device> dev, Byte addr, Packet p, Send send) {
        if (!voice(p))
            return;
        auto& d = dev[addr];
        if (!managed) {
            route(dev, d, p);
            send(0, p);
            return;
        }
        ++d.received;
        int row = find(addr);
        if (row < 0)
            return;
        if (!row && p.header >> 4) {
            if ((p.header >> 4) == 1)
                panel(dev, p, send);
            return;
        }
        for (unsigned col = 0; col < 7; col++) {
            if (!enabled(row, col))
                continue;
            if (col < 2) {
                auto local = p;
                local.status = (p.status & 240) | row; // isolate each source's held notes
                send(col + 1, local);
            } else {
                auto& dest = slots[col - 1];
                if (dest.addr && dest.output && dest.addr != addr) {
                    slots[row].channels[col - 2] |= 1u << (p.status & 15);
                    dev[dest.addr].q.push(p);
                }
            }
        }
    }
    void refresh(bool active) {
        if (!slots[0].addr || (!dirty && audio == active))
            return;
        audio = active;
        dirty = false;
        for (int pad = 0; pad < 40; pad++) {
            int row = 4 - pad / 8 + int(shift);
            unsigned col = pad % 8;
            auto& s = slots[row];
            auto& color = visible[pad];
            color = 0;
            if (!s.input)
                continue;
            if (col == 7) {
                color = s.mute ? 5 : s.addr ? 2 : 0;
                continue;
            }
            if (!available(row, col))
                continue;
            bool live = s.addr && (col < 2 ? active : slots[col - 1].addr != 0);
            color = s.routes & (1u << col) ? (live && !s.mute ? 21 : 9) : live ? 1 : 0;
        }
    }
    unsigned leds(Packet* tx, unsigned capacity) {
        unsigned n = 0;
        for (Byte pad = 0; pad < 40 && n < capacity; pad++)
            if (sent[pad] != visible[pad])
                tx[n++] = {0x19, 0x96, pad, visible[pad]};
        return n;
    }
    void delivered(const Packet* tx, unsigned n) {
        for (unsigned i = 0; i < n; ++i)
            if (tx[i].a < 40)
                sent[tx[i].a] = tx[i].b;
    }
};
} // namespace bridge
