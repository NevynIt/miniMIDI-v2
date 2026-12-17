#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <span>

namespace bridge {
using Byte = uint8_t;
using Bytes = std::span<const Byte>;
struct Pair {
    Byte in{}, out{}, inSize{}, outSize{};
    bool audio{}, valid{};
    Byte itf{}, rxCables{}, txCables{};
};
// TinyUSB passes either an interface with alternate settings or an entire IAD.
// Inspect all AudioStreaming alternates, but only open MIDI 1.0 alternate zero.
template <class Report> Pair inspect(Bytes data, Report report) {
    Pair p{};
    bool midi = false, audio = false;
    Byte endpoint = 0;
    Byte itf = 0, alt = 0, protocol = 0;
    while (!data.empty()) {
        if (data.size() < 2 || data[0] < 2 || data[0] > data.size())
            return {};
        auto d = data.first(data[0]);
        data = data.subspan(d.size());
        if (d[1] == 4) {
            if (d.size() < 9)
                return {};
            endpoint = 0;
            itf = d[2];
            alt = d[3];
            protocol = d[7];
            midi = d[5] == 1 && d[6] == 3 && alt == 0 && protocol == 0;
            audio = d[5] == 1 && d[6] == 2;
            p.audio |= audio;
        }
        if (audio)
            report(itf, alt, protocol, d);
        if (midi && d[1] == 37 && d.size() >= 4 && d[2] == 1 && 4u + d[3] <= d.size() && endpoint) {
            if (endpoint == p.in)
                p.rxCables = d[3];
            if (endpoint == p.out)
                p.txCables = d[3];
        }
        if (d[1] != 5)
            continue;
        if (d.size() < 7)
            return {};
        if (!midi || (d[3] & 3) != 2)
            continue;
        if ((p.in || p.out) && p.itf != itf)
            continue;
        endpoint = d[2];
        p.itf = itf;
        unsigned n = d[4] + 256u * d[5];
        Byte ep = d[2];
        if (!(ep & 15) || (ep & 112) || n < 4 || n > 64 || n % 4)
            continue;
        if ((ep & 128) && !p.in) {
            p.in = ep;
            p.inSize = n;
        }
        if (!(ep & 128) && !p.out) {
            p.out = ep;
            p.outSize = n;
        }
    }
    p.valid = true;
    return p;
}
struct Packet {
    Byte header, status, a, b;
};
static_assert(sizeof(Packet) == 4);
inline bool voice(Packet p) {
    auto cin = p.header & 15;
    return cin >= 8 && cin <= 14 && cin == (p.status >> 4) && p.a < 128 &&
           (cin == 12 || cin == 13 || p.b < 128);
}
struct Queue {
    std::array<Packet, 128> packets{};
    unsigned head{}, size{}, drops{};
    uint16_t channels{};
    void panic() {
        head = size = 0;
        for (int ch = 0; ch < 16; ++ch)
            if (channels & (1u << ch)) {
                packets[size++] = {11, Byte(176 + ch), 64, 0};
                packets[size++] = {11, Byte(176 + ch), 120, 0};
            }
        channels = 0;
    }
    void push(Packet p) {
        if (!voice(p))
            return;
        if (size == packets.size()) {
            ++drops;
            panic();
            return;
        }
        p.header &= 15;
        if (p.header == 12 || p.header == 13)
            p.b = 0;
        channels |= 1u << (p.status & 15);
        packets[(head + size++) % packets.size()] = p;
    }
    unsigned drain(Packet* out, unsigned capacity) {
        unsigned n = 0;
        while (size && n < capacity) {
            out[n++] = packets[head++ % packets.size()];
            --size;
        }
        return n;
    }
};
struct Device {
    Pair ep{};
    bool mounted{}, reading{}, writing{};
    alignas(4) Packet rx[16]{}, tx[16]{};
    Queue q;
    unsigned received{}, sent{}, errors{};
    uint32_t retry{};
};

inline bool canRoute(const Device& src, const Device& dst) {
    return &src != &dst && src.mounted && src.ep.in && dst.mounted && dst.ep.out;
}
inline void route(std::span<Device> devices, Device& src, Packet p) {
    if (!voice(p))
        return;
    ++src.received;
    for (auto& dst : devices)
        if (canRoute(src, dst))
            dst.q.push(p);
}
struct Format {
    unsigned channels{}, width{}, bits{};
    void parse(Byte protocol, Bytes d) {
        if (d.size() < 3 || d[1] != 36)
            return;
        if (protocol == 32) {
            if (d[2] == 1 && d.size() >= 16 && d[5] == 1)
                channels = d[10];
            if (d[2] == 2 && d.size() >= 6 && d[3] == 1) {
                width = d[4];
                bits = d[5];
            }
        } else if (protocol == 0 && d[2] == 2 && d.size() >= 8 && d[3] == 1) {
            channels = d[4];
            width = d[5];
            bits = d[6];
        }
    }
    unsigned bytes48() const { return 48 * channels * width; }
};
} // namespace bridge
