#pragma once
#include "core.hpp"
#include "ring.hpp"

namespace hub {
// Same bounded transfers in the IRQ, foreground USB task and offline fixture.
// The hardware callbacks must never wait for the other end.
struct SerialFlow {
    static constexpr unsigned depth = 2048;
    Ring<depth> rx, tx;
    void discard(Port &stats) {
        stats.dropped += rx.size() + tx.size();
        rx.clear();
        tx.clear();
    }
    template <class Read, class Writable, class Write>
    void pump(Port &stats, Read read, Writable writable, Write write) {
        for (unsigned k = 0; k < 16; ++k) {
            uint8_t v;
            if (!read(v))
                break;
            ++stats.rx;
            if (!rx.put(v))
                ++stats.dropped;
        }
        for (unsigned k = 0; k < 16 && writable(); ++k) {
            uint8_t v;
            if (!tx.take(v))
                break;
            write(v);
            ++stats.tx;
        }
    }
    template <class Read, class Writable, class Write>
    void poll(Port &stats, Read read, Writable writable, Write write) {
        uint8_t buf[128];
        unsigned space = depth - tx.size();
        if (space) {
            unsigned n = read(buf, space < sizeof buf ? space : sizeof buf);
            for (unsigned k = 0; k < n; ++k)
                tx.put(buf[k]);
        }
        unsigned n = 0, limit = writable();
        while (n < sizeof buf && n < limit && rx.take(buf[n]))
            ++n;
        if (n)
            stats.dropped += n - write(buf, n);
    }
};
} // namespace hub
