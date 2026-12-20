#pragma once
#include <iterator>
#include "wire.hpp"
#include "project.hpp"
#include "arrangement.hpp"
#include "dsp/program.hpp"
#include <algorithm>

namespace concert {
using namespace mm;
constexpr unsigned Ring = 8, Hop = 3, Second = SlotsPerSecond;
constexpr uint8_t song[] = {
#include "after.inc"
};
inline unsigned cursor;
inline bool readSong(void* dst, unsigned n) {
    if (n > sizeof(song) - cursor)
        return false;
    std::memcpy(dst, song + cursor, n);
    cursor += n;
    return true;
}
inline constexpr auto cues = studio::scorebook::arrangement(5);

// The R08 SQP1 player runs on A. Queue a burst of simultaneous releases
// ahead of transmission instead of discarding the ninth MIDI event.
struct Player {
    Midi queue[48]{};
    unsigned read = 0, write = 0, errors = 0, actions = 0, scenes = 0, maxQueue = 0;
    int scene = -1;
    unsigned colour = 18, wet = 50, brightness = 64, minor = 0, third[128]{};
    void push(bool off, unsigned key, unsigned velocity) {
        while (key > 84)
            key -= 12;
        while (key < 48)
            key += 12;
        if (write - read == std::size(queue)) {
            ++errors;
            return;
        }
        queue[write++ % std::size(queue)] = {3, uint8_t(off ? 0x80 : 0x90), uint8_t(key), uint8_t(velocity)};
        maxQueue = std::max(maxQueue, write - read);
    }
    static void midi(void* p, const mini::Output& o) {
        if (o.port == mini::Port::Cue)
            return;
        auto& s = *static_cast<Player*>(p);
        auto m = o.midi;
        unsigned op = m.status & 240;
        if (op != 0x90 && op != 0x80)
            return;
        bool off = op == 0x80 || !m.b;
        s.push(off, m.a, m.b);
        if (o.track == 7) {
            if (!off)
                s.third[m.a] = s.minor ? 3 : 4;
            s.push(off, m.a + s.third[m.a], m.b);
            s.push(off, m.a + 7, m.b);
        }
    }
    static void cue(void* p, const mini::CueOutput& c) {
        auto& s = *static_cast<Player*>(p);
        ++s.actions;
        switch (c.target) {
        case 3:
            s.scene = c.value;
            break;
        case 4:
            s.minor = c.value;
            break;
        case 5:
            s.colour = 11 + 9 * c.value;
            s.wet = 26 + 5 * c.value;
            break;
        case 6:
            s.brightness = c.value;
            break;
        default:
            ++s.errors;
        }
    }
    mini::Sequencer seq{{this, midi, nullptr, cue}};
    bool load() {
        cursor = 0;
        if (!studio::loadScore(seq, readSong) || cursor != sizeof(song) || seq.rows() != 85)
            return false;
        seq.bind(&cues);
        seq.play();
        return true;
    }
    void send(unsigned k, unsigned end, Wire& tx) {
        if (k < end - Second)
            seq.advance(Frames);
        else if (k == end - Second)
            seq.panic();
        if (scene >= 0) {
            if (!seq.request(
                    {mini::Op::Scene, {0, scene}, mini::When::NextBar, 0, {}, studio::scorebook::sceneId}))
                ++errors;
            ++scenes;
            scene = -1;
        }
        Batch b;
        while (read != write && b.count < 8)
            b.append(queue[read++ % std::size(queue)]);
        tx.midi(b, k);
        tx.set(23, 0, actions);
        tx.set(24, 0, colour | (wet << 8));
        tx.set(25, 0, brightness);
        constexpr unsigned pads[] = {0, 2, 5, 7};
        tx.set(29, 0, scenes ? pads[((scenes - 1) / 2) % 4] : 0);
    }
};

// Velvet's two pole kernels and multiply. Slots use 32 samples and edits
// commit on a 64-sample boundary. Same topology, carry both words of state
// as in DSP-VM R18. The delay line belongs to the bus, outside either patch.
struct Velvet {
    static_assert(DSP_PRECISION == 16 && DSP_FIXED);
    dsp::Word first[2]{}, second[2]{};
    dsp::Sample gain;
    decltype(dsp::native(8)->group) pole = nullptr;
    void prepare(bool alternate) {
        pole = dsp::native(8)->group;
        second[1] = dsp::toWord(alternate ? dsp::midiLevel(5) : dsp::encode(.22));
        gain = alternate ? dsp::midiLevel(86) : dsp::encode(.94);
    }
    void carry(const Velvet& old) {
        first[0] = old.first[0];
        second[0] = old.second[0];
    }
    void block(Block& b, unsigned colour) {
        first[1] = dsp::toWord(dsp::midiLevel(colour));
        for (auto& x : b)
            x = dsp::scale(pole(pole(x, first), second), gain);
    }
};
struct Take {
    uint32_t slot;
    uint16_t actions, flags;
    Block audio;
};
static_assert(sizeof(Take) == 72);
struct Node {
    Board board;
    unsigned total, errors = 0, attacks = 0, releases = 0, held = 0, peakHeld = 0, actions = 0;
    unsigned request = 0, phase = 0, edit = 0, undo = 0, returns = 0, pad = 0;
    Player player;
    Synth synth;
    Track<14> history;
    Velvet fx[2];
    Take take{};
    bool prepare(Board b, unsigned slots) {
        board = b;
        total = slots;
        if (board == A)
            return player.load();
        if (board == C) {
            fx[0].prepare(false);
            fx[1].prepare(true);
        }
        return true;
    }
    void prime(unsigned k, Wire& tx) {
        tx = {};
        if (board == A)
            player.send(k, total, tx);
        tx.seal(board, k, DefaultLead);
    }
    void process(unsigned k, const Wire& x, const Wire& y, Wire& tx) {
        tx = {};
        const auto target = k + Hop;
        Receipt r;
        bool ok = x.valid(Board((board + 1) % 3), k, DefaultLead) &&
                  y.valid(Board((board + 2) % 3), k, DefaultLead);
        if (!ok)
            ++errors;
        if (board == A) {
            if (target < total)
                player.send(target, total, tx);
            take.slot = k;
            take.actions = ok ? y.get(23, 0) : 0;
            take.flags = ok ? y.get(26, 0) : 0;
            if (ok)
                y.unpack(1, take.audio);
            else
                std::memset(take.audio, 0, sizeof(Block));
            actions = take.actions;
            if (ok && k >= 2 * Hop && y.read32(27, 0) == k - 2 * Hop + 1)
                ++returns;
        } else if (board == B && ok) {
            Batch b;
            if (!y.decode(k, b))
                ++errors;
            else {
                r = synth.apply(k, b);
                attacks += r.on;
                releases += r.off;
                held = r.held;
                peakHeld = std::max(peakHeld, held);
                Block dry;
                synth.render(dry);
                unsigned level = 96 + y.get(25, 0);
                for (auto& v : dry)
                    v = pcm(int(v) * int(level) / 224);
                tx.audio(1, dry);
                actions = y.get(23, 0);
                tx.set(23, 0, actions);
                tx.set(24, 0, y.get(24, 0));
                tx.set(26, 0, request);
                tx.set(29, 0, y.get(29, 0));
                tx.put32(27, 0, k + 1);
            }
        } else if (board == C && ok && k >= Hop) {
            actions = y.get(23, 0);
            unsigned colour = y.get(24, 0) & 255, wet = y.get(24, 0) >> 8;
            if (k % Second == 0) {
                if (!phase && y.get(26, 0) == 1) {
                    fx[1].carry(fx[0]);
                    phase = 1;
                    edit = k;
                } else if (phase == 1 && request == 2) {
                    fx[0].carry(fx[1]);
                    phase = 2;
                    undo = k;
                }
            }
            Block dry, mix;
            y.unpack(1, dry);
            std::memcpy(history.at(k), dry, sizeof dry);
            echo(dry, history.at(k - Delay), mix);
            fx[phase == 1].block(mix, colour);
            for (unsigned j = 0; j < Frames; ++j)
                mix[j] = pcm((dry[j] * int(96 - wet) + mix[j] * int(wet + 32)) / 128);
            tx.audio(1, mix);
            tx.audio(2, dry);
            // Four stations, every two bars. The position follows the score clock.
            pad = y.get(29, 0);
            tx.set(23, 0, actions);
            tx.set(26, 0, pad | (phase << 4) | (colour << 8));
            tx.put32(27, 0, y.read32(27, 0));
        }
        tx.seal(board, target, DefaultLead, r);
    }
};
} // namespace concert
