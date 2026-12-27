#pragma once
#include "../../D01/final/contract.hpp"

namespace minimidi {
using Byte = std::uint8_t;

// Complete MIDI 1.0 short message. Omitted bytes are zero, never running status.
struct Message {
    Byte status, a, b;
    constexpr unsigned length() const noexcept {
        if (status < 0x80) return 0;
        if (status < 0xf0) return status >= 0xc0 && status < 0xe0 ? 2 : 3;
        switch (status) {
            case 0xf2: return 3;
            case 0xf1: case 0xf3: return 2;
            case 0xf6: case 0xf8: case 0xfa: case 0xfb: case 0xfc:
            case 0xfe: case 0xff: return 1;
            default: return 0; // reserved or SysEx framing
        }
    }
    constexpr bool valid() const noexcept {
        const auto n = length();
        return n && a < 128 && b < 128 && (n >= 2 || !a) && (n == 3 || !b);
    }
    constexpr bool release() const noexcept {
        return (status >> 4) == 8 || ((status >> 4) == 9 && b == 0);
    }
};

// Port indexes a prepared route. A HAL batch needs no clock argument.
// Locally scheduled events use offsets 0..31 from the block start.
struct Event { Message message; Byte port, offset; };
enum class Delivery { ok, invalid, unordered, full, unavailable };

// Value-initialize with {}. Owner writes, then shares const references.
// One window per block. A rejection leaves the destination unchanged.
class MidiWindow {
public:
    static constexpr unsigned capacity = 51;
    unsigned size() const noexcept { return used; }
    unsigned room() const noexcept { return capacity - used; }
    const Event& operator[](unsigned i) const noexcept { return events[i]; } // i < size()
    void clear() noexcept { used = 0; }

    [[nodiscard]] Delivery append(Byte port, Message m, unsigned offset = 0) noexcept {
        if (!m.valid() || offset >= 32) return Delivery::invalid;
        if (used && events[used-1].offset > offset) return Delivery::unordered;
        if (!room()) return Delivery::full;
        events[used++] = {m,port,Byte(offset)};
        return Delivery::ok;
    }

    // Replace a separate output. For equal offsets the left input goes first.
    [[nodiscard]] Delivery merge(const MidiWindow& left, const MidiWindow& right) noexcept {
        if (this == &left || this == &right) return Delivery::invalid;
        if (left.size() + right.size() > capacity) return Delivery::full;
        unsigned i=0, j=0;
        while (i < left.size() || j < right.size()) {
            const bool takeLeft = j == right.size() ||
                (i < left.size() && left[i].offset <= right[j].offset);
            events[i+j] = takeLeft ? left[i] : right[j];
            if (takeLeft) ++i;
            else ++j;
        }
        used = Byte(i+j);
        return Delivery::ok;
    }

    // Replace a separate routed output. Fanout without filtering just shares a const view.
    [[nodiscard]] Delivery select(const MidiWindow& source, Byte port) noexcept {
        if (&source == this) return Delivery::invalid;
        clear();
        for (unsigned i=0; i<source.size(); ++i)
            if (source[i].port == port) events[used++] = source[i];
        return Delivery::ok;
    }
private:
    Byte used;
    Event events[capacity];
};
static_assert(sizeof(Event)==5 && sizeof(MidiWindow)==256);
static_assert(std::is_trivial_v<MidiWindow>);

// Append in prepared frame order, never fold an expired cue into another turn.
template<std::size_t N, std::size_t F>
[[nodiscard]] Delivery schedule(Track<MidiWindow,N,F>& track, std::uint64_t frame,
                                Byte port, Message m) noexcept {
    const Block block = frame >> 5;
    if (block < track.current() || block-track.current() > F) return Delivery::unavailable;
    auto* out = track.edit(block-track.current());
    return out ? out->append(port,m,frame & 31) : Delivery::unavailable;
}

// Single owner. Raw bytes, including NUL. Exact writes and reads, no partial consumption.
// Caller supplies disjoint arrays of at least count bytes.
class ByteStream {
    Byte data[64]{};
    unsigned head = 0, count = 0;
public:
    unsigned size() const noexcept { return count; }
    unsigned room() const noexcept { return 64-count; }
    [[nodiscard]] bool write(const Byte* src, unsigned n) noexcept {
        if (!src || n > room()) return false;
        for (unsigned i=0; i<n; ++i) data[(head+count+i)&63] = src[i];
        count += n;
        return true;
    }
    [[nodiscard]] bool read(Byte* dst, unsigned n) noexcept {
        if (!dst || n > count) return false;
        for (unsigned i=0; i<n; ++i) dst[i] = data[(head+i)&63];
        head = (head+n)&63;
        count -= n;
        return true;
    }
};

struct Session { std::uint32_t id, generation; };

// Stable nonzero registry ID per detachable function. Use MidiWindow or ByteStream.
// All calls and views serialized by the owner. End views and quiesce adapters
// before detach. Never recycle an ID/generation while stale work can exist.
template<class Stream>
class Endpoint {
public:
    struct Pair { Stream rx, tx; }; // directions relative to Engine
    explicit Endpoint(std::uint32_t id) noexcept : id_(id) {}
    Endpoint(const Endpoint&) = delete;
    Endpoint& operator=(const Endpoint&) = delete;

    [[nodiscard]] Session attach() noexcept {
        if (!id_ || live || generation == UINT32_MAX) return {};
        live = true;
        return {id_,++generation};
    }
    Pair* access(Session s) noexcept {
        return live && s.id == id_ && s.generation == generation ? &pair : nullptr;
    }
    [[nodiscard]] bool detach(Session s) noexcept {
        if (!access(s)) return false;
        live = false;
        pair = {};
        return true;
    }
private:
    Pair pair{};
    const std::uint32_t id_;
    std::uint32_t generation = 0;
    bool live = false;
};
} // namespace minimidi
