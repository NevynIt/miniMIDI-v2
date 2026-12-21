#pragma once
#include "host.hpp"
#include "panel.hpp"

namespace r96 {
// Glue for the four logical input ports in 7abeff1. Replace this shim with
// R100's per-voice owner when integrating layers. No changes to Panel or Music.
struct Live {
    live::Panel& p;
    uint32_t owner[4]{};
    uint32_t conflicts{};
    static unsigned port(const Event& e) {
        constexpr Byte pc[] = {3, 1, 0, 2};
        return e.origin == Origin::Pc ? pc[e.cable] : e.origin == Origin::Guest ? 2 : e.cable;
    }
    void release(unsigned port) {
        auto& m = p.m;
        // Playback sources 4..11, the delay lines and transport survive detach.
        constexpr int src[] = {0, 3, 1, 2};
        auto belongs = [&](int s) { return s == src[port] || (!port && s >= m.direct && s < m.sources); };
        for (auto& v : m.voice)
            if (belongs(v.src))
                v = {};
        for (int s = 0; s < m.sources; ++s) {
            if (!belongs(s))
                continue;
            m.pedal[s] = false;
            int keep = 0;
            for (int i = 0; i < m.queued; ++i)
                if (m.queue[i].port != m.from[s])
                    m.queue[keep++] = m.queue[i];
            m.queued = keep;
        }
        if (!port) {
            memset(p.keyOwner, 0, sizeof p.keyOwner);
            p.heldCount = 0;
        } else if (port == 1) {
            p.shift = p.used = p.armingLine = false;
            p.layerPad = p.confirm = p.action = -1;
            p.clearStep();
            memset(p.pressed, 0, sizeof p.pressed);
            memset(p.audition, 0, sizeof p.audition);
        }
        owner[port] = 0;
    }
    void retire(Origin, uint32_t id) {
        for (unsigned port = 0; port < 4; ++port)
            if (owner[port] == id)
                release(port);
    }
    void dispatch(const Event& e) {
        auto k = port(e);
        // One writer per logical port. Physical keys and the dedicated guest
        // can take over their own ports from an earlier simulation.
        if (owner[k] && owner[k] != e.session) {
            if (e.origin != Origin::Apc && e.origin != Origin::Guest) {
                ++conflicts;
                return;
            }
            release(k);
        }
        owner[k] = e.session;
        if (k != 1 && (e.status & 240) == 176 && e.data1 == 123)
            release(k); // Base CC123 would call global Panel::lost().
        else if (!p.m.panic || (k == 1 && e.data1 == 91 && (e.status & 240) == 144 && e.data2)) {
            p.event(k, e.status, e.data1, e.data2);
            if (p.m.panic)
                p.lost(); // Forget Shift + Stop even if their releases never arrive.
        }
    }
    template <class H> void block(H& host) {
        // A single sustain message can fan out to nine inputs. Leave space
        // in Live's patch block for the fan-out and sequenced notes.
        host.drain([this](Origin o, uint32_t id) { retire(o, id); }, [this](const Event& e) { dispatch(e); },
                   64, [this] { return p.m.queued < 16; });
    }
};
} // namespace r96
