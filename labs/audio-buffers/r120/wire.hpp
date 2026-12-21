#pragma once
#include <cstdint>
#include <cstring>
#include <initializer_list>

// R9 v1, fixed writers. Derived from Audio Buffers R02 src/wire.hpp.
// FIFO words are host integers, MSB first on the pin. Do not send C structs.
namespace r120 {
constexpr unsigned Rate = 48000, Frames = 48, Words = 8, Slots = 16, Hop = 3;
constexpr unsigned BlockWords = Frames * Words, SlotBytes = 2 * Frames;
enum class Role : uint8_t { A, B, C, D };
constexpr unsigned pin(Role r) {
    return r == Role::A ? 4 : r == Role::B ? 6 : r == Role::C ? 5 : 0;
}
constexpr Role owner(unsigned gpio) {
    return gpio == 4 ? Role::A : gpio == 5 ? Role::C : gpio == 6 ? Role::B : Role::D;
}
enum Pair : unsigned { Main = 2, Send = 4, Bridge = 6, Aux = 8 };
enum Port : unsigned { Notes = 10, Computer = 11, Control = 12 };
enum class State : uint8_t { Data = 1, Map = 2, Resume = 3 };
enum class Result : uint8_t {
    Ok,
    Missing,
    Check,
    Format,
    Source,
    Run,
    Boot,
    Revision,
    Number,
    Origin,
    Epoch,
    Forbidden,
    Panic,
    Muted
};
struct Peer {
    Role role;
    uint32_t run, boot, revision, epoch;
    bool valid() const { return pin(role) && run && boot && revision; }
};
struct Stereo {
    int16_t pcm[Frames * 2]{};
};
struct Event {
    uint8_t offset, source;
    uint32_t session;
    uint8_t length, status, a, b;
    bool valid() const {
        if (offset >= Frames || !session || status < 0x80 || a > 127 || b > 127)
            return false;
        if (status >= 0xf0)
            return status >= 0xf8 && length == 1 && !a && !b;
        return (status & 0xe0) == 0xc0 ? length == 2 && !b : length == 3;
    }
};
struct Batch {
    static constexpr unsigned Capacity = 8;
    uint32_t loss = 0;
    unsigned count = 0;
    Event events[Capacity]{};
    bool append(Event e) {
        if (!e.valid() || count >= Capacity || (count && e.offset < events[count - 1].offset))
            return false;
        events[count++] = e;
        return true;
    }
};

// Fixed address for every 16-bit position. Mask validity indicates that a
// sender produced this particular block. Absence and valid zero are distinct.
struct Wire {
    uint32_t data[BlockWords];
    static constexpr uint32_t PairMask(Pair p) { return 3u << unsigned(p); }
    static constexpr bool audio(Pair p) {
        return p == Main || p == Send || p == Bridge || p == Aux;
    }
    uint16_t get(unsigned frame, unsigned ch) const {
        return uint16_t(data[frame * Words + ch / 2] >> ((ch & 1) ? 0 : 16));
    }
    void set(unsigned frame, unsigned ch, uint16_t x) {
        auto &w = data[frame * Words + ch / 2];
        unsigned shift = (ch & 1) ? 0 : 16;
        w = (w & ~(0xffffu << shift)) | (uint32_t(x) << shift);
    }
    uint32_t read32(unsigned frame, unsigned ch = 0) const {
        return uint32_t(get(frame, ch)) << 16 | get(frame + 1, ch);
    }
    void put32(unsigned frame, unsigned ch, uint32_t x) {
        set(frame, ch, uint16_t(x >> 16));
        set(frame + 1, ch, uint16_t(x));
    }
    uint32_t number() const { return read32(8); }
    uint32_t origin() const { return read32(10); }
    uint32_t mask() const { return read32(14); }
    Role writer() const { return Role(get(1, 0) & 255); }
    State type() const { return State(get(0, 0) & 255); }
    bool panic() const { return (get(0, 0) & 0x100u) != 0; }
    void mark(uint32_t bits) { put32(14, 0, mask() | bits); }
    static uint32_t source(Role r, uint32_t k) {
        return r == Role::A ? k : k < Hop ? UINT32_MAX : k - Hop;
    }
    // Top byte identifies the class. Low byte is the local position.
    static uint16_t descriptor(Role r, unsigned ch) {
        if (ch == 15 || (r == Role::B && (ch == 6 || ch == 7 || ch == Computer)))
            return 0;
        unsigned cls = ch == 1 ? 1 : ch < 10 ? 2 : ch < 12 ? 3 : ch == 12 ? 4 : 5;
        return uint16_t(cls << 8 | ch);
    }
    void begin(Peer p, uint32_t k, bool stop = false, bool resume = false) {
        std::memset(data, 0, sizeof data);
        State state = resume && !stop ? State::Resume : k % 100 == 0 ? State::Map : State::Data;
        set(0, 0, uint16_t((stop ? 0x100 : 0) | unsigned(state)));
        set(1, 0, uint16_t(0x100 | unsigned(p.role)));
        put32(2, 0, p.run);
        put32(4, 0, p.boot);
        put32(6, 0, p.revision);
        put32(8, 0, k);
        put32(10, 0, source(p.role, k));
        put32(12, 0, p.epoch);
        put32(14, 0, 3);
        if (state == State::Map)
            for (unsigned ch = 1; ch < Slots; ++ch)
                set(15 + ch, 0, descriptor(p.role, ch));
        for (unsigned i = 0; i < Frames; ++i)
            set(i, 1, uint16_t(k * Frames + i));
    }
    bool audioAllowed(Pair pair) const {
        return audio(pair) && !panic() &&
               (pair == Bridge ? writer() != Role::B : origin() != UINT32_MAX);
    }
    bool put(Pair pair, const Stereo &s) {
        if (!audioAllowed(pair))
            return false;
        for (unsigned i = 0; i < Frames; ++i)
            data[i * Words + unsigned(pair) / 2] =
                uint32_t(uint16_t(s.pcm[2 * i])) << 16 | uint16_t(s.pcm[2 * i + 1]);
        mark(PairMask(pair));
        return true;
    }
    // R02 two-sum check. Omit just the two check words in this stream.
    uint32_t check(unsigned stream = 0) const {
        uint32_t x = 1, y = 0;
        for (unsigned i = 0; i < Frames; ++i) {
            if (stream) {
                if (i != 6 && i != 7) {
                    x += get(i, stream);
                    y += x;
                }
            } else {
                for (unsigned j = 0; j < Words; ++j) {
                    const uint32_t word = data[i * Words + j];
                    x += i >= 46 && j == 0 ? 0 : (word >> 16);
                    y += x;
                    x += uint16_t(word);
                    y += x;
                }
            }
            if ((i & 7) == 7) {
                x %= 65521u;
                y %= 65521u;
            }
        }
        return y << 16 | x;
    }
    bool midi(Port ch, const Batch &batch) {
        if ((ch != Notes && ch != Computer) || (ch == Computer && writer() == Role::B) || panic() ||
            batch.count > Batch::Capacity || (mask() & (1u << ch)))
            return false;
        for (unsigned i = 0; i < batch.count; ++i)
            if (!batch.events[i].valid() ||
                (i && batch.events[i].offset < batch.events[i - 1].offset))
                return false;
        set(0, ch, uint16_t(0x0100 | batch.count));
        set(1, ch, uint16_t(10 * batch.count));
        put32(2, ch, number());
        put32(4, ch, batch.loss);
        for (unsigned i = 0; i < batch.count; ++i) {
            unsigned at = 8 + 5 * i;
            const auto &e = batch.events[i];
            set(at, ch, uint16_t(e.offset << 8 | e.source));
            put32(at + 1, ch, e.session);
            set(at + 3, ch, uint16_t(e.length << 8 | e.status));
            set(at + 4, ch, uint16_t(e.a << 8 | e.b));
        }
        put32(6, ch, check(ch));
        mark(1u << ch);
        return true;
    }
    void seal() { put32(46, 0, check()); }

    Result inspect(Peer p, uint32_t k) const {
        if (!p.valid() || writer() != p.role)
            return Result::Source;
        if (read32(2) != p.run)
            return Result::Run;
        if (read32(4) != p.boot)
            return Result::Boot;
        if (number() != k)
            return Result::Number;
        if (read32(46) != check())
            return Result::Check;
        if (panic())
            return Result::Panic;
        if (read32(6) != p.revision)
            return Result::Revision;
        if (read32(12) != p.epoch)
            return Result::Epoch;
        if (origin() != source(p.role, k))
            return Result::Origin;
        if (get(1, 0) >> 8 != 1 ||
            (type() != State::Data && type() != State::Map && type() != State::Resume))
            return Result::Format;
        const uint32_t bits = mask();
        if ((bits & 3) != 3 || (bits & ~0x7fffu) ||
            (p.role == Role::B && (bits & (PairMask(Bridge) | 1u << Computer))))
            return Result::Forbidden;
        if (type() == State::Map)
            for (unsigned ch = 1; ch < Slots; ++ch)
                if (get(15 + ch, 0) != descriptor(p.role, ch))
                    return Result::Format;
        for (unsigned i = 0; i < Frames; ++i) {
            if (get(i, 1) != uint16_t(Frames * k + i))
                return Result::Number;
            if (get(i, 15) || (p.role == Role::B && (data[i * Words + 3] || get(i, Computer))))
                return Result::Forbidden;
        }
        for (Pair pair : {Main, Send, Bridge, Aux}) {
            uint32_t m = PairMask(pair);
            if ((bits & m) && ((bits & m) != m || !audioAllowed(pair)))
                return Result::Format;
        }
        return Result::Ok;
    }
};
static_assert(sizeof(Wire) == 1536 && sizeof(Stereo) == 192);

// A validation result borrows a stable, complete DMA snapshot until the
// consumer finishes. Every rejected read actively replaces old output.
class Input {
    const Wire *w;

  public:
    Result result;
    Input(const Wire *block, Peer expected, uint32_t k)
        : w(block), result(block ? block->inspect(expected, k) : Result::Missing) {}
    bool ok() const { return result == Result::Ok; }
    bool has(unsigned slot) const { return ok() && slot < Slots && (w->mask() & (1u << slot)); }
    bool read(Pair pair, Stereo &out) const {
        if (!Wire::audio(pair) || !has(pair)) {
            out = {};
            return false;
        }
        for (unsigned i = 0; i < Frames; ++i) {
            out.pcm[2 * i] = int16_t(w->get(i, pair));
            out.pcm[2 * i + 1] = int16_t(w->get(i, unsigned(pair) + 1));
        }
        return true;
    }
    bool read(Port ch, Batch &out) const {
        out = {};
        if ((ch != Notes && ch != Computer) || !has(ch))
            return false;
        unsigned n = w->get(0, ch) & 255;
        if (n > Batch::Capacity || w->get(0, ch) >> 8 != 1 || w->get(1, ch) != n * 10 ||
            w->read32(2, ch) != w->number() || w->read32(6, ch) != w->check(ch))
            return false;
        out.loss = w->read32(4, ch);
        for (unsigned i = 0; i < n; ++i) {
            unsigned at = 8 + 5 * i;
            uint16_t x = w->get(at, ch), y = w->get(at + 3, ch), z = w->get(at + 4, ch);
            if (!out.append({uint8_t(x >> 8), uint8_t(x), w->read32(at + 1, ch), uint8_t(y >> 8),
                             uint8_t(y), uint8_t(z >> 8), uint8_t(z)})) {
                out = {};
                return false;
            }
        }
        return true;
    }
    uint32_t origin() const { return ok() ? w->origin() : UINT32_MAX; }
    uint32_t number() const { return ok() ? w->number() : UINT32_MAX; }
    const Wire *raw() const { return ok() ? w : nullptr; }
};
} // namespace r120
