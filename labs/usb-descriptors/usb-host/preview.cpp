#include "patchbay.hpp"
#include "../engine/duet/encoders.hpp"
using namespace bridge;
namespace {
Patchbay b;
Device d[7];
Queue local[2];
int knobs[] = {0, 66, 100, 0, 0, 20, 100, 0};
void send(Byte part, Packet p) {
    if (part == 1 && p.status == 0xbe && p.a >= 48 && p.a <= 55) {
        int k = p.a - 48;
        if (k == 3 && !knobs[7] && !knobs[3])
            knobs[7] = 64;
        knobs[k] = duet::turn(k, knobs[k], p.b);
        if (k == 0 || k == 4) {
            constexpr int depth[] = {66, 12, 115, 37, 20, 96, 11, 121};
            knobs[k + 1] = depth[k + knobs[k]];
        }
    }
    if (part && part <= 2)
        local[part - 1].push(p);
}
} // namespace
extern "C" int edit(int cmd, int i, int value) {
    if (i < 0 || i > 127)
        return 0;
    if (cmd == 0 && i < 6) {
        Byte addr = i + 1;
        d[addr].mounted = value;
        d[addr].ep = {129, 2, 64, 64, false, true, 1, 2, 2};
        if (value > 1) {
            if (!(value & 2))
                d[addr].ep.in = 0;
            if (!(value & 4))
                d[addr].ep.out = 0;
        }
        if (value)
            b.attach(addr, i ? Identity{1, Byte(i), unsigned(i)} : Identity{0x09e8, 0x004e, 1}, d[addr].ep);
        else
            b.detach(d, addr, send);
    }
    if (cmd == 1)
        b.receive(d, 1, {25, 144, Byte(i), Byte(value)}, send);
    if (cmd == 2)
        b.refresh(value);
    if (cmd == 3 && i < 40)
        return b.visible[i];
    if (cmd == 4 && i < 6) {
        unsigned hits = 0;
        for (int j = 0; j < 7; j++)
            if (b.enabled(i, j) && (j < 2 || d[j].mounted))
                hits |= 1u << j;
        return hits;
    }
    if (cmd == 5 && i <= 6) {
        Byte status = value >> 16;
        Byte header = (status >> 4) | (i == 6 ? 16 : 0);
        b.receive(d, i == 6 ? 1 : i + 1, {header, status, Byte(value >> 8), Byte(value)}, send);
    }
    if (cmd == 6 && i < 7) {
        Packet p;
        auto& q = i < 2 ? local[i] : d[i].q;
        if (q.drain(&p, 1))
            return p.status << 16 | p.a << 8 | p.b;
    }
    if (cmd == 7 && i < 8)
        return knobs[i];
    if (cmd == 8) {
        b = Patchbay{};
        for (auto& device : d)
            device = {};
        for (auto& q : local)
            q = {};
        int defaults[] = {0, 66, 100, 0, 0, 20, 100, 0};
        std::copy_n(defaults, 8, knobs);
    }
    if (cmd == 9)
        return b.shift;
    return 0;
}
