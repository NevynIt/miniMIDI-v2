#pragma once
#include "fixtures.hpp"
#include <cassert>
#ifndef __EMSCRIPTEN__
#include <vector>
#endif

namespace replay {
// Deterministic payloads in place of a physical class driver. The offline
// reference tap lives outside the firmware's fixed stream pool.
struct Traffic {
    bridge::PacketClock clock;
    uint32_t packets{}, bytes{}, hash = 2166136261u;
#ifndef __EMSCRIPTEN__
    std::vector<Byte> capture;
#endif
    void transfer(Hub& hub, Stream& stream, unsigned offset, Bytes source, unsigned units) {
        while (!source.empty()) {
            auto page = hub.page(stream.lease, offset / pageBytes);
            assert(!page.empty());
            auto dest = page.subspan(offset % pageBytes);
            unsigned n = std::min(source.size(), dest.size());
            std::memcpy(dest.data(), source.data(), n);
            for (Byte value : dest.first(n)) {
                hash = (hash ^ value) * 16777619u;
#ifndef __EMSCRIPTEN__
                capture.push_back(value);
#endif
            }
            source = source.subspan(n);
            offset += n;
            bytes += n;
        }
        ++packets;
        hub.complete(stream.lease, units);
    }
    void frame(Hub& hub, Stream& s, const Option& o, unsigned elapsed) {
        if (o.audio()) {
            bridge::Mode mode{};
            mode.rate = o.rate;
            unsigned frames = clock.frames(mode);
            // Left-aligned signed 16-bit tags in each advertised slot.
            Byte packet[bridge::budget];
            unsigned n = 0;
            assert(frames * o.channels * o.width <= o.packet && o.packet <= sizeof packet);
            for (unsigned f = 0; f < frames; ++f)
                for (unsigned ch = 0; ch < o.channels; ++ch) {
                    auto sample = uint16_t((s.units + f) * 31u + ch * 173u + 1u);
                    for (unsigned padding = 2; padding < o.width; ++padding)
                        packet[n++] = 0;
                    packet[n++] = Byte(sample);
                    packet[n++] = Byte(sample >> 8);
                }
            transfer(hub, s, (packets % 4u) * o.packet, {packet, n}, frames);
        } else if (o.kind == Kind::Storage && elapsed % 8 == 0) {
            Byte block[512];
            for (unsigned i = 0; i < sizeof block; ++i)
                block[i] = Byte(i + packets);
            transfer(hub, s, (packets % 4u) * 512, block, 1);
        } else if ((o.kind == Kind::MidiIn || o.kind == Kind::MidiOut) && elapsed % 10 == 0) {
            Byte op = (packets & 1) ? 8 : 9;
            Byte event[] = {Byte(o.cable << 4 | op), Byte(op << 4), Byte(36 + (packets / 2) % 48),
                            Byte(op == 9 ? 96 : 0)};
            transfer(hub, s, (packets % 64u) * 4, event, 1);
        }
    }
};
} // namespace replay
