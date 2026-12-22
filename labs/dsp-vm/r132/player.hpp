#pragma once
#include "library.hpp"
#include "notes.hpp"

namespace atlas {
constexpr unsigned Frames = 48;
struct Voice {
    Word35 op[11]{};
    unsigned env = 0, key = 0, slot = None;
    bool down = false, live = false;
};
#if !defined(__arm__)
unsigned fixed(unsigned id, Block35 *b);
#endif
struct Player {
    Library bank{};
    Voice v[Voices]{};
    unsigned peak = 0, drops = 0;
    void release(Voice &voice) {
        if (voice.live && voice.slot != None)
            --bank.slots[voice.slot].voices;
        voice = {};
    }
    // Retire finished tails on the setup side, never during audio.
    void retire() {
        for (auto &voice : v)
            if (voice.live && !voice.down && !voice.env)
                release(voice);
    }
    void panic() {
        bank.cancel();
        for (auto &voice : v)
            release(voice);
        bank.muted = true;
    }
    bool note(unsigned key, unsigned velocity) {
        if (bank.muted || key >= 128 || velocity >= 128)
            return false;
        if (!velocity) {
            for (auto &voice : v)
                if (voice.live && voice.down && voice.key == key) {
                    voice.down = false;
                    return true;
                }
            return false;
        }
        unsigned count = 0;
        Voice *free = nullptr;
        for (auto &voice : v) {
            if (voice.live)
                ++count;
            else if (!free)
                free = &voice;
        }
        if (!free) {
            ++drops;
            return false;
        }
        if (++count > peak)
            peak = count;
        free->key = key;
        free->op[8] = steps[key];
        free->op[9] = velocity;
        free->live = free->down = true;
        free->slot = bank.current;
        if (free->slot != None)
            ++bank.slots[free->slot].voices;
        return true;
    }
    // A small resident triangle keeps the keyboard playable on first-load failure.
    static void fallback(Voice &w, int32_t *sum, unsigned n) {
        for (unsigned i = 0; i < n; ++i) {
            if (w.down && w.env < 2048)
                w.env += 16;
            else if (!w.down && w.env)
                --w.env;
            w.op[0] += w.op[8];
            int x = int(w.op[0] >> 16) - 32768;
            sum[i] += (((x < 0 ? -x : x) - 16384) * int(w.env) >> 14) * int(w.op[9]) >> 7;
        }
    }
    void render(int32_t *sum, unsigned n) {
        bank.rendering = true;
        for (auto &w : v)
            if (w.live) {
                if (w.slot == None) {
                    fallback(w, sum, n);
                    continue;
                }
                w.op[10] = n;
#if defined(__arm__)
                r35::Binding call{reinterpret_cast<Entry35>(bank.addr(w.slot) + 1), nullptr, nullptr};
                call.call(w.op, w.env, w.down, sum, nullptr);
#else
                Block35 b{w.op, &w.env, sum, w.down, nullptr, nullptr};
                fixed(bank.program(w.slot), &b);
#endif
            }
        bank.rendering = false;
    }
};
} // namespace atlas
