#pragma once
// The same Fixed16 Studio tables, starter and instrument on all three platforms.
#ifndef R12_PAGES
#define R12_PAGES 16
#endif
#include "../r64/starter.hpp"
#include "../sampler/instrument.hpp"

namespace r76 {
#include "night.inc"

enum Program : unsigned { Reed, Halo, Pocket, Soft };
enum Media : unsigned { Absent, Mounted, MissingChime, ChangedChime };
enum Command : unsigned { Card = 256, Ember, ReadFault };
constexpr unsigned frames = samples::Block, chime = 2, none = 0xffffffffu;
constexpr unsigned streamPages = R12_PAGES - 3;
static_assert(frames == 64 && streamPages >= 13);
using Keys = starter::Keys<starter::Shared>;
struct Press {
    uint16_t route;
    uint8_t key;
    unsigned id; // 0 = starter, none = sample retired before its Note Off
};
struct Meter {
    unsigned attacks{}, softPeak{}, samplePeak{}, combined{}, cuts{}, fallbacks{}, errors{}, clips{};
    unsigned verified{}, preload{}, reads{}, bytes{}, maxBurst{}, maxRead{}, resets{};
};
struct Deck {
    Keys keys{};
    samples::Instrument player;
    Press held[48]{};
    uint16_t routes[samples::MaxVoices]{};
    unsigned down{}, selection{Soft}, media{}, ready{}, failRead{};
    int retireL{}, retireR{};
    Meter meter{};

    void panic() {
        down = 0;
        retireL = retireR = 0;
        keys.reset();
        player.silence();
        for (auto &fx : player.fx)
            fx.reset();
    }
    void reset() {
        panic();
        player.index = {};
        player.preset = nullptr;
        player.cache.clear();
        player.stats = {};
        player.wet = false;
        for (auto &fx : player.fx)
            fx = studio::FxImage::ember();
        meter = {};
        selection = Soft;
        media = ready = failRead = 0;
    }
    // A verified, immutable pack is the sole source. Reads are synchronous in this rehearsal.
    const uint8_t *read(samples::Request q) const {
        if (q.file >= 12 || !q.size || q.size > samples::PageBytes)
            return nullptr;
        unsigned length = offsets[q.file + 1] - offsets[q.file];
        if (q.offset > length || q.size > length - q.offset || media == Absent ||
            (q.file == chime && (media != Mounted || failRead)))
            return nullptr;
        return originals + offsets[q.file] + q.offset;
    }
    bool verify(unsigned state) {
        samples::Index map;
        if (!map.open(mmi, sizeof mmi) || map.head->files != 12 || map.head->programs != 3 ||
            map.head->zones != 10)
            return false;
        for (unsigned i = 0; i < 12; ++i) {
            unsigned size = offsets[i + 1] - offsets[i];
            if (size != map.files[i].size || (i == chime && state == MissingChime))
                return false;
            const auto *src = originals + offsets[i];
            uint32_t crc = ~0u;
            if (i == chime && state == ChangedChime) {
                uint8_t changed = src[0] ^ 1;
                crc = samples::update(crc, &changed, 1);
                crc = samples::update(crc, src + 1, size - 1);
            } else
                crc = samples::update(crc, src, size);
            meter.verified += size;
            if (~crc != map.files[i].crc)
                return false;
        }
        return true;
    }
    void choose(unsigned pc) {
        if (pc > Soft)
            return;
        selection = pc;
        if (pc != Soft && (!(ready & (1u << pc)) || !player.select(pc))) {
            selection = Soft;
            ++meter.fallbacks;
        }
    }
    void lose(unsigned state) {
        media = state;
        failRead = 0;
        ready &= state == Absent ? 0u : ~(1u << Halo);
        if (state != Absent)
            ++meter.errors;
        for (auto &v : player.voices)
            if (v.z && (state == Absent || v.z->file == chime)) {
                ++meter.cuts;
                // Only the disappearing layer contributes to the ramp. No I/O
                // or shared master fade. A fully empty page cannot be recovered.
                if (auto page = player.cache.find(*v.z, v.pos)) {
                    auto x = samples::get(*v.z, *page, v.pos);
                    int env = v.env.level >> 15;
                    retireL += ((x.left * env) >> 15) * v.left >> 14;
                    retireR += ((x.right * env) >> 15) * v.right >> 14;
                }
                v.z = nullptr;
            }
        player.cache.pending = nullptr;
        if (!ready) {
            player.silence();
            player.cache.clear();
            player.preset = nullptr;
            for (unsigned i = 0; i < down; ++i)
                if (held[i].id)
                    held[i].id = none;
        }
        choose(selection);
    }
    // Admission runs at setup or explicit media repair, never on a Program Change.
    // A bad cold set fails as a unit. A live Chime failure isolates just Halo.
    bool mount(unsigned state) {
        if (state > ChangedChime)
            return false;
        if (state == Absent) {
            lose(Absent);
            return true;
        }
        if (!verify(state)) {
            lose(state);
            return false;
        }
        media = Mounted;
        failRead = 0;
        if (!ready) {
            // Player::load resets the sample counters. Keep the entire take,
            // including any losses or steals before a card was removed.
            const auto prior = player.stats;
            if (!player.load(mmi, sizeof mmi))
                return false;
            player.stats = prior;
            player.limit = 6;
            player.streamKBps = 800;
            player.lookahead = 2;
            auto stage = [&](samples::Request q, uint8_t *output) {
                const auto *src = read(q);
                if (!src)
                    return false;
                memcpy(output, src, q.size);
                meter.preload += q.size;
                return true;
            };
            if (!player.cache.prime(player.index, streamPages, stage) || player.cache.startCount != 10) {
                lose(Absent);
                return false;
            }
        }
        // Repairs are accepted only for the exact same immutable files.
        ready = 7;
        return true;
    }
    bool sustain(unsigned route) const {
        for (unsigned i = 0; i < keys.pedalCount; ++i)
            if (keys.pedals[i] == route)
                return true;
        return false;
    }
    void gate(const dsp::Event &e, unsigned route, bool on) {
        if (on) {
            if (down == std::size(held)) {
                ++meter.resets;
                panic();
                return;
            }
            auto &press = held[down++];
            press = {uint16_t(route), uint8_t(e.a), 0};
            ++meter.attacks;
            if (selection == Soft) {
                keys.apply(e);
                return;
            }
            // R12 normally owns one pressed key per pitch. Give each strike its
            // own release identity here, even across presets and source ports.
            player.note(e.a, e.b);
            auto &key = player.keys[e.a];
            key.down = false;
            press.id = key.id;
            for (unsigned i = 0; i < samples::MaxVoices; ++i) {
                auto &v = player.voices[i];
                if (v.z && v.id == press.id)
                    routes[i] = route;
            }
            return;
        }
        for (unsigned i = 0; i < down; ++i) {
            auto p = held[i];
            if (p.route != route || p.key != e.a)
                continue;
            std::move(held + i + 1, held + down, held + i);
            --down;
            if (!p.id)
                keys.apply(e);
            else if (p.id != none) {
                for (auto &v : player.voices)
                    if (v.z && v.id == p.id) {
                        if (sustain(route))
                            v.pedal = true;
                        else
                            player.release(p.key, v.held);
                        break; // NIGHT 8 has one region per matched strike.
                    }
            }
            return;
        }
    }
    void send(unsigned status, unsigned a = 0, unsigned b = 0, unsigned source = 1) {
        if (status == Card) {
            mount(a);
            return;
        }
        if (status == ReadFault) {
            failRead = 1;
            return;
        }
        if (status == Ember) {
            if (player.wet != bool(a)) {
                player.wet = bool(a);
                for (auto &fx : player.fx)
                    fx.reset();
            }
            return;
        }
        if (status == 255) {
            panic();
            return;
        }
        if (status > 255 || a > 127 || b > 127 || !source || source > 16)
            return;
        unsigned type = status >> 4, channel = (status & 15) + 1, route = 32 * source + channel;
        using E = dsp::Event;
        bool on = type == 9 && b;
        E e{0, type == 11 ? E::CC : on ? E::On : E::Off, int(source), int(channel), int(a), int(b)};
        if (type == 12)
            choose(a);
        else if (type == 8 || type == 9)
            gate(e, route, on);
        else if (type == 11) {
            keys.apply(e);
            if (a == 120 || a == 123) {
                down = std::remove_if(held, held + down, [=](Press p) { return p.route == route; }) - held;
            }
            if (a == 64 || a == 120 || a == 123) {
                for (unsigned i = 0; i < samples::MaxVoices; ++i) {
                    auto &v = player.voices[i];
                    if (!v.z || routes[i] != route)
                        continue;
                    if (a == 120)
                        v.z = nullptr;
                    else if (!v.released && (a == 123 || (v.pedal && b < 64)))
                        player.release(v.key, v.held);
                }
            } else
                for (auto &fx : player.fx)
                    fx.cc(a, b);
        }
    }
    unsigned voices(unsigned pc) const {
        if (pc == Soft)
            return keys.active();
        unsigned n = 0;
        for (const auto &v : player.voices)
            if (v.z && v.held.owner->program == pc)
                ++n;
        return n;
    }
    void tick() {
        unsigned burst = 0;
        while (burst < 12 && player.request()) {
            auto q = player.cache.request;
            const auto *src = read(q);
            if (!src || !player.cache.supply(src, q.size)) {
                lose(q.file == chime ? MissingChime : Absent);
                continue;
            }
            ++burst;
            ++meter.reads;
            meter.bytes += q.size;
            meter.maxRead = std::max(meter.maxRead, q.size);
        }
        meter.maxBurst = std::max(meter.maxBurst, burst);
        unsigned soft = keys.active(), sampled = player.active();
        meter.softPeak = std::max(meter.softPeak, soft);
        meter.samplePeak = std::max(meter.samplePeak, sampled);
        meter.combined = std::max(meter.combined, soft + sampled);
        int wide[frames];
        keys.render(wide, {});
        auto l = player.left, r = player.right;
        player.render(l, r);
        for (unsigned i = 0; i < frames; ++i) {
            int gain = int(frames - i);
            int x = l[i] + wide[i] + retireL * gain / int(frames);
            int y = r[i] + wide[i] + retireR * gain / int(frames);
            meter.clips += x < -32768 || x > 32767 || y < -32768 || y > 32767;
            l[i] = dsp::saturate(x);
            r[i] = dsp::saturate(y);
        }
        retireL = retireR = 0;
        if (player.wet) {
            player.fx[0].process(l);
            player.fx[1].process(r);
        }
    }
};
} // namespace r76
