#pragma once
// Alpha USB transport. Bus and callbacks run on core 0. Only drain() runs
// on core 1. No SDK, allocator, IRQ callbacks, musical state or clock required.
#include <array>
#include <atomic>
#include <cstdint>

namespace r96 {
using Byte = uint8_t;
using Packet = std::array<Byte, 4>;
enum class Origin : Byte { Apc, Guest, Pc, Sim, Replay };
constexpr unsigned origins = 5, lamps = 55;
constexpr unsigned slot(Origin o) {
    return static_cast<unsigned>(o);
}
constexpr bool attached(uint32_t token) {
    return token & 1u;
}
constexpr bool panel(Origin o) {
    return o == Origin::Apc || o == Origin::Sim;
}
struct Ticket {
    uint32_t epoch{};
    bool play{};
};
struct Event {
    Origin origin;
    Byte cable, status, data1, data2;
    bool play{};
    uint32_t epoch{};
    uint32_t session, us; // Receipt time modulo 2^32, never a sort key.
};
// Inspect interface classes before publishing a mounted hub child. Never
// retain pointers into TinyUSB's reusable descriptor buffer.
struct Port {
    bool cdc{}, audio{}, midi{}, mounted{};
    bool describe(const Byte* p, unsigned len) {
        *this = {};
        if (len < 9 || p[0] != 9 || p[1] != 2 || (p[2] + 256u * p[3]) != len)
            return false;
        while (len >= 2 && p[0] >= 2 && p[0] <= len) {
            if (p[1] == 4 && p[0] >= 9) {
                cdc |= p[5] == 2;
                audio |= p[5] == 1 && p[6] == 2;
                midi |= p[5] == 1 && p[6] == 3;
            }
            len -= p[0];
            p += p[0];
        }
        return !len;
    }
};
struct Counts {
    uint32_t rx[4]{}, drops{}, tx{}, busy{}, completed{};
};

// One FIFO preserves wire arrival order, including equal timestamps and wrap.
// Reserve room for each source so a guest burst cannot swallow an APC release.
// The sole producer owns in[], the sole consumer acknowledges each copied slot.
class Events {
    static constexpr unsigned quota[origins] = {32, 16, 32, 32, 16};
    static constexpr unsigned capacity = 128;
    static_assert(quota[0] + quota[1] + quota[2] + quota[3] + quota[4] == capacity);
    Event data[capacity]{};
    uint32_t in[origins]{}, head{}, tail{};
    std::atomic<uint32_t> published{}, out[origins]{};

  public:
    bool push(const Event& e) {
        auto i = slot(e.origin);
        if (in[i] - out[i].load(std::memory_order_acquire) >= quota[i])
            return false;
        data[head % capacity] = e;
        ++in[i];
        published.store(++head, std::memory_order_release);
        return true;
    }
    bool pop(Event& e) {
        if (tail == published.load(std::memory_order_acquire))
            return false;
        e = data[tail++ % capacity];
        auto& ack = out[slot(e.origin)];
        ack.store(ack.load(std::memory_order_relaxed) + 1, std::memory_order_release);
        return true;
    }
};

template <class Bus> class Host {
    Bus& bus;
    Events fifo;
    // Token low nibble = origin and attached bit. A token can't address
    // another port even if the driver immediately reuses an interface index.
    std::atomic<uint32_t> link[origins]{};
    uint32_t seen[origins]{}; // consumer only
    struct Binding {
        Byte idx = 255;
        bool flush = false;
    } binding[origins];
    bool native = false, started = false, enabled = false;

    uint32_t renew(Origin o, bool online) {
        auto& state = link[slot(o)];
        auto next = (state.load(std::memory_order_relaxed) & ~15u) + 16 + 2 * slot(o) + unsigned(online);
        state.store(next, std::memory_order_release);
        return next;
    }
    uint32_t bind(Origin o, Byte idx) {
        if (online(o))
            return 0;
        binding[slot(o)] = {idx, false};
        return renew(o, true);
    }
    template <class Retire> uint32_t sync(Origin o, Retire& retire) {
        auto& last = seen[slot(o)];
        auto now = session(o);
        if (last != now) {
            if (attached(last))
                retire(o, last);
            last = now;
        }
        return now;
    }

  public:
    // Optional R97 hooks, core 0 only. Observe even a packet that cannot
    // be enqueued. A FIFO renewal must not forget a held physical Shift.
    Ticket (*observe)(const Event&) = nullptr;
    void (*disconnected)(Origin) = nullptr;
    Counts count[origins]{}; // core 0, accepted USB writes vs completed packets
    uint32_t rejected{};
    std::atomic<uint32_t> stale{}; // consumer writes, CDC reads
    explicit Host(Bus& b) : bus(b) {}
    bool begin(bool powerCleared) {
        if (!started) {
            started = true;
            native = bus.device();
            enabled = native && powerCleared && bus.pio();
        }
        return native; // A failed host must leave native recovery running.
    }
    bool hosting() const { return enabled; }
    void poll() {
        if (native)
            bus.serviceDevice();
        if (enabled) {
            bus.serviceHost();
            for (auto o : {Origin::Apc, Origin::Sim}) {
                auto& b = binding[slot(o)];
                if (b.flush) {
                    bus.flush(b.idx);
                    b.flush = false;
                }
            }
        }
    }
    uint32_t session(Origin o) const { return link[slot(o)].load(std::memory_order_acquire); }
    bool online(Origin o) const { return attached(session(o)); }
    uint32_t pc() { return native ? bind(Origin::Pc, 255) : 0; }
    uint32_t replay() { return bind(Origin::Replay, 255); }

    // MIDIStreaming mounts only. A single guest input is intentionally
    // distinct from a two-cable panel. A broken panel cannot become a guest.
    uint32_t mount(Byte idx, uint16_t vid, uint16_t pid, Byte rx, Byte tx) {
        if (!enabled || idx == 255 || !rx || token(idx))
            return 0;
        Origin o = Origin::Guest;
        if (vid == 0x09e8 && pid == 0x004e)
            o = Origin::Apc;
        else if (vid == 0xf00d && pid == 0x0096)
            o = Origin::Sim;
        if (panel(o) && (rx != 2 || tx != 2))
            return 0;
        return bind(o, idx);
    }
    uint32_t token(Byte idx) const {
        if (idx != 255)
            for (auto o : {Origin::Apc, Origin::Guest, Origin::Sim})
                if (binding[slot(o)].idx == idx)
                    return session(o);
        return 0;
    }
    bool detach(uint32_t id) {
        if (!attached(id))
            return false;
        auto i = (id & 15u) >> 1;
        auto o = Origin(i);
        if (i >= origins || id != session(o))
            return false;
        binding[i] = {};
        renew(o, false);
        if (disconnected)
            disconnected(o);
        return true;
    }
    bool receive(uint32_t id, const Packet& p, uint32_t us) {
        const auto i = (id & 15u) >> 1;
        const auto o = Origin(i);
        const auto cable = Byte(p[0] >> 4), cin = Byte(p[0] & 15);
        const auto limit = o == Origin::Pc ? 4 : o == Origin::Guest ? 1 : 2;
        if (!attached(id) || i >= origins || id != session(o) || cable >= limit || cin < 8 || cin > 14 ||
            cin != p[1] >> 4 || p[2] > 127 || p[3] > 127) {
            ++rejected;
            return false;
        }
        Event e{o, cable, p[1], p[2], p[3], false, 0, id, us};
        if (observe) {
            const auto t = observe(e);
            e.epoch = t.epoch;
            e.play = t.play;
        }
        if (!fifo.push(e)) {
            ++count[i].drops;
            // A note-off may have been lost. Invalidate this lane immediately.
            // Keep the interface bound and make the next packet use a fresh lease.
            renew(o, true);
            return false;
        }
        ++count[i].rx[cable];
        return true;
    }
    bool sendLamp(uint32_t id, const Packet& p) {
        const auto i = (id & 15u) >> 1;
        const auto o = Origin(i);
        Byte n = p[2];
        bool lamp = n < 40 || (n >= 64 && n < 72) || (n >= 82 && n < 87) || n == 91 || n == 93;
        if (!panel(o) || !attached(id) || id != session(o) || p[0] != 0x19 || (p[1] >> 4) != 9 || !lamp ||
            p[3] > 127) {
            ++rejected;
            return false;
        }
        auto& b = binding[i];
        if (!bus.write(b.idx, p)) {
            ++count[i].busy;
            return false;
        }
        b.flush = true;
        ++count[i].tx;
        return true;
    }
    void complete(Byte idx, unsigned bytes) {
        auto id = token(idx);
        if (id)
            count[(id & 15u) >> 1].completed += bytes / 4;
    }
    // Retire even on an empty or full FIFO. Recheck before each dispatch so
    // disconnect + same-index rejoin within one block cannot revive old events.
    struct Always {
        bool operator()() const { return true; }
    };
    template <class Retire, class Dispatch, class Ready = Always>
    void drain(Retire retire, Dispatch dispatch, unsigned budget = 64, Ready ready = {}) {
        for (unsigned i = 0; i < origins; ++i)
            sync(Origin(i), retire);
        Event e;
        while (budget-- && ready() && fifo.pop(e)) {
            if (sync(e.origin, retire) == e.session)
                dispatch(e);
            else
                stale.store(stale.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
        }
    }
};

// One cache per target. The Live panel supplies the actual 55 wire packets.
// Call once per heartbeat. Never spin on a full TX FIFO or cache a failed write.
struct Lamps {
    uint32_t session{};
    unsigned next{};
    std::array<Packet, lamps> sent{};
    template <class H, class Read> void paint(H& host, Origin o, Read read) {
        const auto id = host.session(o);
        if (!attached(id) || !panel(o))
            return;
        if (id != session) {
            session = id;
            next = 0;
            sent = {};
        }
        unsigned left = 8;
        for (unsigned n = 0; n < lamps && left; ++n) {
            const auto p = read(next);
            if (p[0] && p != sent[next]) {
                if (!host.sendLamp(id, p))
                    return;
                sent[next] = p;
                --left;
            }
            next = (next + 1) % lamps;
        }
    }
};
} // namespace r96
