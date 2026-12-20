#pragma once

// A small, allocation-free receiver for one logical instrument. Ingress stamps
// each event once, before the USB/TDM fork. Route generations belong to paths,
// not to musical voices. A changed path can release an existing owner's note.
#include <cstdint>

namespace r48 {
enum Path : uint8_t { Disconnected, USB, TDM };
enum Result : uint8_t { None, Attack, Release, Deferred, Pedal, Stale, Duplicate, Orphan,
                        Muted, Full, Invalid, Changed, Dropped, Silenced, Resumed };
struct Packet {
    uint32_t generation, serial;
    uint8_t source;  // 0 or 1. Resolve endpoint identity before calling.
    Path path;
    uint8_t status, key, value;
};

struct Binding {
    uint32_t generation = 1, last = 0;
    uint16_t pedal = 0; // one bit per MIDI channel
    Path path = Disconnected;
};
struct Voice {
    uint8_t source, channel, key, velocity;
    bool down;
};

template<unsigned Capacity> struct Receiver {
    Binding ports[2]{};
    Voice voices[Capacity]{};
    bool paused = false;

    // Sink methods take a stable voice index. No replay or re-attack when
    // switching transports. Removal invalidates only this source's state.
    template<class Sink> Result route(unsigned source, Path path, Sink &sink) {
        if (source >= 2 || path > TDM) return Invalid;
        auto &port = ports[source];
        if (port.path == path) return None;
        ++port.generation;
        port.path = path;
        if (path == Disconnected) {
            port.pedal = 0;
            port.last = 0;
            for (unsigned i = 0; i < Capacity; ++i) {
                auto &v = voices[i];
                if (v.velocity && v.source == source) {
                    v = {};
                    sink.kill(i);
                }
            }
        }
        return Changed;
    }
    template<class Sink> Result panic(Sink &sink) {
        if (paused) return None;
        paused = true;
        for (auto &p : ports) {
            ++p.generation;
            p.pedal = 0;
        }
        for (auto &v : voices) v = {};
        sink.silence();
        return Silenced;
    }
    Result resume() {
        if (!paused) return None;
        for (auto &p : ports) ++p.generation;  // also reject work created while paused
        paused = false;
        return Resumed;
    }
    template<class Sink> Result receive(const Packet &m, Sink &sink) {
        if (m.source >= 2 || !m.serial || m.key > 127 || m.value > 127) return Invalid;
        const unsigned status = m.status >> 4;
        const uint8_t channel = m.status & 15;
        if (status != 8 && status != 9 && !(status == 11 && m.key == 64)) return Invalid;
        if (paused) return Muted;
        auto &port = ports[m.source];
        if (!port.path || m.path != port.path || m.generation != port.generation) return Stale;
        // A single, ordered sequence per logical source, preserved on route
        // changes. Rebind before wrap. Stale copies cannot advance this counter.
        if (m.serial <= port.last) return Duplicate;
        port.last = m.serial;
        const auto mask = uint16_t(1u << channel);
        if (status == 11) {
            if (m.value >= 64) port.pedal |= mask;
            else {
                port.pedal &= ~mask;
                for (unsigned i = 0; i < Capacity; ++i) {
                    auto &v = voices[i];
                    if (v.velocity && v.source == m.source && v.channel == channel && !v.down) {
                        v = {};
                        sink.off(i);
                    }
                }
            }
            return Pedal;
        }
        unsigned match = Capacity, empty = Capacity;
        for (unsigned i = 0; i < Capacity; ++i) {
            const auto &v = voices[i];
            if (!v.velocity) {
                if (empty == Capacity) empty = i;
            } else if (v.source == m.source && v.channel == channel && v.key == m.key) {
                match = i;
                break;
            }
        }
        if (status == 9 && m.value) {
            const unsigned i = match == Capacity ? empty : match;
            if (i == Capacity) return Full;
            voices[i] = {m.source, channel, m.key, m.value, true};
            sink.on(i, m.key, m.value);
            return Attack;
        }
        if (match == Capacity || !voices[match].down) return Orphan;
        voices[match].down = false;
        if (port.pedal & mask) return Deferred;
        voices[match] = {};
        sink.off(match);
        return Release;
    }
};
} // namespace r48
