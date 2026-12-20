#pragma once
#include "../src/music.hpp"

// R15 storage pages are an adapter outside the 32-frame audio tracks.
// Each voice of the tape effect is processed in ordinary miniMIDI slots.
namespace tape {
constexpr unsigned Frames = mm::Rate / 100, Bytes = 2048, PeriodUs = 10000;
constexpr unsigned Echo = 3000, Loop = 30000;
static_assert(Frames == 15 * mm::Frames);
using Word = uint32_t;
struct Stereo {
    mm::Sample l, r;
    bool operator==(const Stereo &b) const { return l == b.l && r == b.r; }
};
struct Audio {
    Stereo samples[Frames];
};
static_assert(sizeof(Stereo) == 4 && sizeof(Audio) == 1920);

constexpr Word crcEntry(Word v) {
    for (unsigned i = 0; i < 8; i++)
        v = (v >> 1) ^ ((0u - (v & 1u)) & 0xedb88320u);
    return v;
}
struct Table {
    Word entries[256]{};
    constexpr Table() {
        for (unsigned i = 0; i < 256; i++)
            entries[i] = crcEntry(i);
    }
};
inline Word update(Word state, const void *buf, unsigned bytes) {
    static constexpr Table crc{};
    const auto *p = static_cast<const uint8_t *>(buf);
    while (bytes--)
        state = (state >> 8) ^ crc.entries[(state ^ *p++) & 255];
    return state;
}

enum class Check : uint8_t { OK, Damaged, Stale };
// One little-endian transaction, even for the final page. The serial is
// the page position plus its lap number times the tape length in pages.
struct Page {
    Word magic, index, lap;
    Audio audio;
    uint8_t pad[112];
    Word crc;
    void seal(Word length, Word serial) {
        magic = 0x3531544d;
        index = serial % length;
        lap = serial / length;
        std::memset(pad, 0, sizeof pad);
        crc = ~update(~0u, this, Bytes - 4);
    }
    Check check(Word length, Word serial) const {
        if (magic != 0x3531544d || crc != ~update(~0u, this, Bytes - 4))
            return Check::Damaged;
        return index == serial % length && lap == serial / length ? Check::OK : Check::Stale;
    }
};
static_assert(sizeof(Page) == Bytes);

constexpr Word Never = UINT32_MAX;
struct Request {
    Word due = Never, serial = 0;
    bool ready = false;
    Check check = Check::OK;
    Page page{};
};
struct Write {
    Word tick;
    Page page;
};

enum class Head { Forward, Reverse, Double };
constexpr unsigned lanes(Head head) { return head == Head::Forward ? 1 : head == Head::Reverse ? 2 : 3; }
// Tap 0 is the old page directly under the writer. Tap 1 is either a
// reverse reader or a 2x reader requiring two adjacent source pages.
// Pin all input generations at the start of the ten-millisecond window.
inline Word wanted(Head h, Word size, Word tick, unsigned lane) {
    if (!lane)
        return tick;
    const Word position =
        h == Head::Reverse ? (size / 2 + size - tick % size) % size : (size / 2 + tick * 2 + lane - 1) % size;
    return tick + (position + size - tick % size) % size;
}

struct Inputs {
    Audio data[3];
    Stereo other(Head head, unsigned i) const {
        switch (head) {
        case Head::Reverse:
            return data[1].samples[Frames - 1 - i];
        case Head::Double:
            return data[1 + (2 * i) / Frames].samples[(2 * i) % Frames];
        default:
            return {};
        }
    }
};

struct Move {
    Word frame;
    int feedback; // R05 ratio in ten-thousandths
};

struct Controls {
    Move moves[11];
    int at(Word frame) const {
        unsigned i = 0;
        while (i + 1 < 11 && moves[i + 1].frame <= frame)
            i++;
        return moves[i].feedback;
    }
};

// A tap is read before replacing its samples. Only the main head feeds back.
// Explicit monitor mix leaves the moving reader independent of the recording.
inline Stereo record(Stereo dry, Stereo previous, int feedback) {
    return {mm::pcm(dry.l + previous.l * feedback / 10000), mm::pcm(dry.r + previous.r * feedback / 10000)};
}
inline Stereo monitor(Stereo dry, Stereo old, Stereo other) {
    return {mm::pcm((dry.l + old.l) / 2 + other.l / 4), mm::pcm((dry.r + old.r) / 2 + other.r / 4)};
}
struct Effect {
    Head head;
    const Controls &automation;
    void slot(const Inputs &in, const Stereo *live, Stereo *out, Stereo *storage, unsigned offset,
              Word phase) const {
        for (unsigned i = 0; i < mm::Frames; ++i) {
            Stereo old = in.data[0].samples[offset + i];
            storage[i] = record(live[i], old, automation.at(phase + i));
            out[i] = monitor(live[i], old, in.other(head, offset + i));
        }
    }
};
} // namespace tape
