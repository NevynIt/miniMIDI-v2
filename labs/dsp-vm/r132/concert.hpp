#pragma once
#include "player.hpp"

namespace atlas {
constexpr unsigned Blocks = 5000;
struct Event {
    unsigned frame;
    unsigned char key, vel;
};
inline constexpr Event score[] = {
#include "concert.inc"
};
constexpr unsigned count = sizeof score / sizeof *score;

// R99 pitched strips, including the original within-block offsets.
// 2.000 D minor -> first reply at 2.250 -> a warm return before 3.000.
// Traverse every other root while the held chord is still pinned, then
// repeat after its release to force the original out of the pool.
struct Change {
    unsigned id, when;
};
constexpr Change change(unsigned k) {
    if (k == 2100)
        return {127, 2250};
    if (k == 2540)
        return {127, 2540};
    if (k == 2950)
        return {0, 3000};
    if (k == 3100)
        return {127, 3110};
    if (k == 3460)
        return {0, 3460};
    if ((k >= 2400 && k < 2526) || (k >= 3320 && k < 3446))
        return {k < 2526 ? k - 2399 : k - 3319, k};
    return {None, 0};
}
struct Concert {
    Player player{};
    unsigned cursor = 0, hash = 2166136261u, clips = 0, peak = 0, gaps = 0;
    int16_t pcm[Frames]{};
    template <class Media> Status start(Media &media) {
        auto &b = player.bank;
        auto rc = b.stage.open(media);
        if (rc != Status::Ok)
            return rc;
        rc = b.request(0, 0);
        while (rc == Status::Ok && !b.ready)
            rc = b.service(media);
        return rc;
    }
    template <class Media> Status prepare(Media &media, unsigned k) {
        player.retire();
        auto &b = player.bank;
        auto c = change(k);
        if (c.id != None) {
            auto rc = b.request(c.id, c.when);
            if (rc != Status::Ok)
                return rc;
        }
        return b.service(media);
    }
    void audio(unsigned k) {
        auto &b = player.bank;
        b.commit(k);
        unsigned pos = 0;
        int32_t sum[Frames]{};
        while (cursor < count && score[cursor].frame < (k + 1) * Frames) {
            auto e = score[cursor++];
            auto offset = e.frame - k * Frames;
            if (pos < offset)
                player.render(sum + pos, offset - pos);
            player.note(e.key, e.vel);
            pos = offset;
        }
        player.render(sum + pos, Frames - pos);
        bool silent = true;
        for (unsigned j = 0; j < Frames; ++j) {
            int x = sum[j];
            if (x > 32767 || x < -32768)
                ++clips;
            if (unsigned(x < 0 ? -x : x) > peak)
                peak = unsigned(x < 0 ? -x : x);
            pcm[j] = int16_t(x);
            silent &= x == 0;
            hash = (hash ^ uint16_t(x)) * 16777619u;
        }
        if (k >= 2000 && k < 3252 && silent)
            ++gaps;
    }
};
} // namespace atlas
