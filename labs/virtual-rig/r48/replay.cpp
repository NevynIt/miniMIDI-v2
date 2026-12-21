#include "instrument.hpp"
#include "lane.hpp"
#include <new>

// One deterministic step per completed TDM slot. No wall clock, display, heap,
// hardware or recording in the engine. A caller can stream each observation.
namespace r48 {
using namespace lane37;
enum Trial : unsigned {
    Reference, FrameLoss, RenewalLoss, MissingOff, Pair, OldPath, LostPC, PedalSwap, MidiLoss, Count
};
enum Action : unsigned { Input, Move, Detach, Attach, Panic, Resume };
enum Field : unsigned {
    Slot, Epoch, OwnersMap, Present, Offered, Effective, LaneHash, AudioHash, FlagsA, FlagsB, FlagsC,
    DryLow, DryHigh, DryHeld, OtherHeld, FirstPlayed, SecondPlayed, LostFrame, Latched,
    PCGate, PCDown, Sustain, Path1, Path2, Gen1, Gen2, Attacks, Releases, Stales, Copies, Pitches1, Pitches2, Events,
    Columns
};
constexpr unsigned MaxEvents = 6;
struct Event {
    uint32_t action, source, path, generation, serial, midi, result, gates;
};
struct Step {
    uint32_t data[Columns];
    Event events[MaxEvents];
    Sample pcm[Frames][4];
    Wire lane;
};
static_assert(sizeof(Step) == 4 * (Columns + MaxEvents * 8) + 1280);

struct PairScene {
    Owners owners;
    Piano instrument;
    unsigned attacks = 0, releases = 0, stales = 0, copies = 0;
    uint32_t saved = 0;
    unsigned mask(bool onlyDown = false) const {
        unsigned bits = 0;
        for (auto v : owners.voices)
            if (v.velocity && (!onlyDown || v.down)) bits |= 1u << v.source;
        return bits;
    }
    void log(Step &s, Action action, Packet m, Result result) {
        auto &count = s.data[Events];
        if (count >= MaxEvents) __builtin_trap();
        s.events[count++] = {action, m.source, m.path, m.generation, m.serial,
            uint32_t(m.status << 16 | m.key << 8 | m.value), result, mask()};
        attacks += result == Attack;
        releases += result == Release;
        stales += result == Stale;
        copies += result == Duplicate;
    }
    void route(Step &s, unsigned pc, Path to, Action action) {
        auto result = owners.route(pc, to, instrument);
        log(s, action, {owners.ports[pc].generation, 0, uint8_t(pc), to, 0, 0, 0}, result);
    }
    void play(unsigned k, Trial test, Step &s) {
        // These are synthetic inputs to one instrument on C. Both paths use
        // the same timeline as R37 without claiming new physical channels.
        const auto input = [&](uint8_t pc, unsigned serial, uint8_t status, uint8_t key, uint8_t value,
                               uint32_t gen = 0, Path path = Disconnected, bool drop = false) {
            const auto &p = owners.ports[pc];
            Packet event{gen ? gen : p.generation, serial, pc, path ? path : p.path, status, key, value};
            log(s, Input, event, drop ? Dropped : owners.receive(event, instrument));
        };
        if (test == PedalSwap && k == 2144) input(0, 1, 0xb0, 64, 127);
        if (k == 2160) {
            saved = owners.ports[0].generation;
            input(0, 2, 0x90, 60, 96);
            input(1, 2, 0x90, 60, 96);
        }
        // The handover is deliberately synchronized to the grant, never a
        // side-effect of the management writer changing on its own.
        if (k == maps[3].start && s.data[Epoch] == 4) route(s, 0, TDM, Move);
        if (test == OldPath) {
            if (k == 2199) input(0, 2, 0x90, 60, 96, saved, USB);
            if (k == 2201) input(0, 3, 0x80, 60, 0, saved, USB);
            if (k == 2204) input(0, 2, 0x90, 60, 96); // mirrored serial on the new path
        }
        if (k == 2210) input(0, 3, 0x90, 60, 0);
        if (test == PedalSwap) {
            if (k == 2220) {
                saved = owners.ports[0].generation;
                route(s, 0, Disconnected, Detach);
            }
            if (k == 2225) route(s, 0, TDM, Attach);
            if (k == 2226) input(0, 4, 0x90, 60, 96, saved, TDM);
        }
        if (k == 2240) {
            input(1, 3, 0x80, 60, 19, 0, Disconnected, test == LostPC);
            saved = owners.ports[1].generation;
        }
        if (test == LostPC) {
            if (k == 2300) input(0, 4, 0x90, 64, 88);
            if (k == 2310) input(0, 5, 0x80, 64, 0);
            if (k == 2401) input(1, 4, 0x90, 67, 96, saved, TDM);
            if (k == 2410) input(1, 5, 0x80, 67, 0);
            if (k == 2475) input(1, 6, 0x90, 62, 92);
            if (k == 2545) input(1, 7, 0x80, 62, 0);
        }
    }
    void capture(Step &s) {
        auto *d = s.data;
        d[Latched] = owners.paused;
        d[PCGate] = mask();
        d[PCDown] = mask(true);
        d[Sustain] = unsigned(!!owners.ports[0].pedal) | (unsigned(!!owners.ports[1].pedal) << 1);
        for (unsigned i = 0; i < 2; ++i) {
            d[Path1+i] = owners.ports[i].path;
            d[Gen1+i] = owners.ports[i].generation;
        }
        // Both scripted PC parts use MIDI 60..91. Expose exact sounding
        // pitches as well as a per-source gate, including sustained voices.
        for (auto v : owners.voices) if (v.velocity) {
            if (v.key < 60 || v.key >= 92) __builtin_trap();
            d[Pitches1+v.source] |= 1u << (v.key-60);
        }
        d[Attacks] = attacks;
        d[Releases] = releases;
        d[Stales] = stales;
        d[Copies] = copies;
        for (auto &frame : s.pcm) frame[3] = instrument.next();
    }
};

struct Rig {
    Node nodes[3];
    Wire sources[3][Ring];
    PairScene scene;
    uint32_t held[2]{};
    unsigned slot, panicAt, resumeAt;
    Trial trial;
    void start(Trial mode, unsigned stop, unsigned resume) {
        slot = 0;
        trial = mode;
        panicAt = stop;
        resumeAt = resume;
        held[0] = held[1] = 0;
        scene = PairScene{};
        scene.owners.ports[0].path = USB;
        scene.owners.ports[1].path = TDM;
        for (unsigned i = 0; i < 3; ++i) {
            auto &n = *new (&nodes[i]) Node{};
            n.id = i;
            for (unsigned k = 0; k < Hop; ++k)
                n.prepare(k, nullptr, sources[i][k]);
        }
    }
    static void blankMidi(Wire &wire, unsigned channel, unsigned k) {
        Wire empty{};
        empty.midi(Batch{}, k);
        for (unsigned f = 0; f < Frames; ++f) wire.set(f, channel, empty.get(f, 1));
    }
    void discardMidi(unsigned t) {
        if (!nodes[A].schedule.at(t)) return;
        auto &tx = sources[A][t%Ring];
        blankMidi(tx, 1, t);
        blankMidi(tx, 4, t);
    }
    void silence(unsigned k) {
        nodes[B].first = {};
        nodes[B].second = {};
        std::memset(nodes[C].delay, 0, sizeof nodes[C].delay);
        held[0] = held[1] = 0;
        // Flush all three already staged musical slots, retaining management
        // words, grants, numbered pilots, and R29 panel controls.
        for (unsigned t = k; t < k + Hop; ++t) {
            discardMidi(t);
            for (unsigned f = 0; f < Frames; ++f) {
                sources[B][t%Ring].set(f, 2, 0);
                sources[B][t%Ring].set(f, 5, 0);
                sources[C][t%Ring].set(f, 3, 0);
            }
        }
    }
    void next(Step &s) {
        s = {};
        auto *d = s.data;
        const unsigned k = slot++;
        d[Slot] = k;
        if (k == panicAt) {
            scene.log(s, Panic, {}, scene.owners.panic(scene.instrument));
            silence(k);
        }
        if (k == resumeAt && k > panicAt) scene.log(s, Resume, {}, scene.owners.resume());
        const auto *current = nodes[A].schedule.at(k);
        auto &a = sources[A][k%Ring];
        // A dropped source release produces a VALID empty batch. Losing the
        // frame containing the same note on the wire instead breaks its check.
        if (trial == MissingOff && k == 1490) blankMidi(a, 1, k);
        d[LostFrame] = Frames; // no gap
        if (trial == FrameLoss && k == 2197) d[LostFrame] = 13;
        if (trial == RenewalLoss && k == Return - Notice) d[LostFrame] = 6;
        if (trial == MidiLoss && k == 1490) d[LostFrame] = 4;
        if (d[LostFrame] != Frames)
            for (auto &src : sources)
                std::memset(src[k%Ring].data[d[LostFrame]], 0, Words*sizeof(uint32_t));

        const Wire *inputs[] = {&a, &sources[B][k%Ring], &sources[C][k%Ring]};
        const auto firstBefore = nodes[B].played;
        for (unsigned i = 0; i < 3; ++i) {
            Record r{};
            Wire local;
            nodes[i].step(k, inputs, local, sources[i][(k + Hop)%Ring], r);
            d[FlagsA+i] = r.flags;
            if (!i) {
                s.lane = local;
                d[LaneHash] = r.lane;
                d[AudioHash] = r.audio;
            } else if (r.lane != d[LaneHash] || r.audio != d[AudioHash] ||
                       std::memcmp(&s.lane, &local, sizeof local)) __builtin_trap();
        }
        // Scrub messages at preparation too. A one-slot Panic followed by
        // Resume cannot leak a queued attack through the three-slot lead.
        if (scene.owners.paused) discardMidi(k + Hop);
        if (current) {
            const auto &map = nodes[A].schedule.active;
            d[Epoch] = map.epoch;
            d[OwnersMap] = map.owners;
        }
        d[Present] = (d[FlagsA] >> 4) & 7;
        d[Offered] = s.lane.get(6,0);
        d[Effective] = s.lane.get(7,0);
        if (nodes[B].played != firstBefore) {
            Batch batch;
            if (!s.lane.decode(k,batch) || batch.count != nodes[B].played-firstBefore) __builtin_trap();
            for (unsigned i = 0; i < batch.count; ++i) {
                const auto msg = batch.messages[i];
                const unsigned n = msg.key - 48;
                if (n > 36) __builtin_trap();
                const uint32_t bit = 1u << (n % 32);
                if (msg.release()) held[n/32] &= ~bit;
                else held[n/32] |= bit;
            }
        }
        d[DryLow] = held[0];
        d[DryHigh] = held[1];
        // An empty batch queries each original synth's real held-voice count.
        d[DryHeld] = nodes[B].first.apply(k, {}).held;
        d[OtherHeld] = nodes[B].second.apply(k, {}).held;
        d[FirstPlayed] = nodes[B].played;
        d[SecondPlayed] = nodes[B].events;
        for (unsigned f = 0; f < Frames; ++f) {
            s.pcm[f][0] = Sample(s.lane.get(f,2));
            s.pcm[f][1] = Sample(s.lane.get(f,3));
            s.pcm[f][2] = Sample(s.lane.get(f,5));
        }
        if (trial >= Pair && trial <= PedalSwap) scene.play(k, trial, s);
        scene.capture(s);
    }
};
static Rig rig;
static Step observation;
} // namespace r48

#ifdef __wasm__
#define EXPOSE(name) __attribute__((export_name(#name)))
#else
#define EXPOSE(name)
#endif
using namespace r48;
extern "C" {
EXPOSE(start) void start(unsigned trial, unsigned panicAt, unsigned resumeAt) {
    if (trial >= Count || (resumeAt < Slots && resumeAt <= panicAt)) __builtin_trap();
    rig.start(Trial(trial), panicAt, resumeAt);
}
EXPOSE(step) Step *step() {
    if (rig.slot >= Slots) __builtin_trap();
    rig.next(observation);
    return &observation;
}
EXPOSE(stride) unsigned stride() { return sizeof(Step); }
EXPOSE(footprint) unsigned footprint() { return sizeof(Rig) + sizeof(Step); }
EXPOSE(receiverBytes) unsigned receiverBytes() { return sizeof(Owners); }
EXPOSE(toneBytes) unsigned toneBytes() { return sizeof(Piano); }
}
#if defined(NATIVE_REPLAY)
#include <cstdio>
#include <cstdlib>
int main(int argc, char **argv) {
    if (argc != 4) return 2;
    start(std::atoi(argv[1]), std::atoi(argv[2]), std::atoi(argv[3]));
    for (unsigned i = 0; i < Slots; ++i)
        if (std::fwrite(step(), sizeof(Step), 1, stdout) != 1) return 3;
}
#endif
