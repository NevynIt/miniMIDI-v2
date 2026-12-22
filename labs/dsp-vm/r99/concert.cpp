// The same APC Live renderer and inputs drive host checks, WAV export and live WASM keys.
#include "music.hpp"
#include "embedded.hpp"
#include "image.hpp"
#include <new>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define API extern "C"
#endif

namespace {
using live::byte;
using live::Music;
Music music;
mmb1::Bank sd, flash;
int16_t audio[128];
bool loaded;
struct Event {
    uint32_t frame;
    byte strip, key, velocity;
};
// Two bars of D minor at 120 BPM. Zero velocity releases a key. The 28-frame
// pickup and the last-frame hat deliberately cross different 48/64 boundaries.
constexpr Event phrase[] = {
    {0, 0, 36, 32},      {28, 2, 62, 80},      {47, 0, 38, 64},      {12000, 0, 38, 84},
    {14580, 2, 62, 0},   {18000, 2, 65, 90},   {24000, 0, 36, 64},   {30000, 0, 39, 68},
    {35600, 2, 65, 0},   {36000, 2, 69, 101},  {36000, 0, 37, 93},   {42000, 0, 38, 62},
    {48000, 0, 36, 96},  {48000, 0, 38, 84},   {54000, 2, 69, 0},    {60000, 2, 72, 112},
    {66000, 0, 42, 64},  {72000, 0, 36, 127},  {72000, 0, 40, 84},   {78000, 2, 72, 0},
    {84000, 0, 37, 95},  {87000, 0, 38, 54},   {90000, 0, 41, 70},   {96000, 0, 43, 86},
    {96000, 2, 62, 85},  {96000, 2, 65, 72},   {96000, 2, 69, 77},   {108000, 5, 72, 115},
    {116000, 5, 72, 0},  {120000, 0, 36, 96},  {126000, 5, 76, 91},  {133000, 5, 76, 0},
    {138000, 0, 38, 88}, {144000, 0, 37, 96},  {144000, 5, 81, 104}, {149990, 2, 69, 0},
    {149992, 2, 65, 0},  {149996, 2, 62, 0},   {153000, 5, 81, 0},   {156000, 0, 38, 92},
    {162000, 2, 65, 76}, {168000, 0, 36, 112}, {168000, 2, 62, 92},  {180000, 2, 65, 0},
    {190000, 2, 62, 0}};
constexpr unsigned events = sizeof phrase / sizeof *phrase;
unsigned cursor = events, scoreFrame = 0;
} // namespace

API void select_bank(unsigned media, unsigned rich) {
    music.richReed = rich != 0;
    music.attacks.bind(media == 2 ? &sd : nullptr, media ? &flash : nullptr);
}
API void pedal(unsigned down) {
    for (int strip : {2, 5})
        music.enqueue(Music::direct + strip, {0, 176, 64, byte(down ? 127 : 0)});
}
API int configure(unsigned media, unsigned rich, unsigned tone, unsigned send) {
    if (!loaded) {
        loaded = mmb1::decode(stageImage, sizeof stageImage, sd) == mmb1::Error::ok &&
                 mmb1::decode(mmb1::embedded, sizeof mmb1::embedded, flash) == mmb1::Error::ok;
        if (!loaded)
            return 0;
    }
    new (&music) Music();
    music.init();
    music.song.tempo = 120;
    music.seq.tempo(120000);
    music.song.strip[2].tone = tone & 127;
    music.song.strip[2].x = send & 127;
    music.song.strip[5].y = send & 127;
    music.song.audio.wet[4] |= 1u << 5;
    select_bank(media, rich);
    cursor = events;
    scoreFrame = 0;
    return 1;
}

API void play_phrase() { cursor = scoreFrame = 0; }
API void controls(unsigned tone, unsigned send) {
    music.song.strip[2].tone = tone & 127;
    music.song.strip[2].x = music.song.strip[5].y = send & 127;
}
API void stop_all() {
    cursor = events;
    music.quiet();
}
API void key_event(int strip, int key, int velocity, int offset) {
    if (strip < 0 || strip >= 8 || key < 0 || key > 127 || velocity < 0 || velocity > 127 || offset < 0 ||
        offset >= 64)
        return;
    music.enqueue(Music::direct + strip,
                  {byte(offset), byte(velocity ? 144 : 128), byte(key), byte(velocity)});
}
API int16_t *process(unsigned count) {
    if (!count || count > 64)
        return nullptr;
    while (cursor < events && phrase[cursor].frame < scoreFrame + count) {
        const auto &e = phrase[cursor++];
        key_event(e.strip, e.key, e.velocity, int(e.frame - scoreFrame));
    }
    scoreFrame += count;
    music.render(audio, count);
    return audio;
}
API unsigned measure(unsigned id) {
    switch (id) {
    case 0:
        return music.attacks.active();
    case 1:
        return music.attacks.hits[1];
    case 2:
        return music.attacks.hits[2];
    case 3:
        return music.attacks.steals;
    case 4:
        return music.drops;
    case 5: {
        unsigned n = 0;
        for (auto &v : music.voice)
            n += v.held;
        return n;
    }
    default:
        return 0;
    }
}

#ifndef __EMSCRIPTEN__
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>
int main() {
    constexpr unsigned frames = 240000;
    using Clock = std::chrono::steady_clock;
    auto *results = fopen("build-r99/render.csv", "w");
    auto *times = fopen("build-r99/host.csv", "w");
    auto *score = fopen("build-r99/score.csv", "w");
    assert(results && times && score);
    fprintf(score, "frame,strip,key,velocity\n");
    for (auto &e : phrase)
        fprintf(score, "%u,%u,%u,%u\n", e.frame, e.strip, e.key, e.velocity);
    fclose(score);
    fprintf(results,
            "take,block,frames,crc32,peak,rms,attacksFlash,attacksSD,peakSlots,steals,drops,heldEnd\n");
    fprintf(times, "take,block,blocks,medianNs,p99Ns,maxNs\n");
    struct Take {
        const char *name;
        int media, rich, tone, send;
    };
    for (auto take : {Take{"full", 2, 1, 86, 74}, Take{"simple", 2, 0, 86, 74}, Take{"flash", 1, 1, 86, 74},
                      Take{"synth", 0, 0, 86, 74}, Take{"dry", 2, 1, 86, 0}, Take{"dark", 2, 1, 18, 74}}) {
        std::vector<int16_t> reference;
        for (unsigned n : {48u, 64u}) {
            std::vector<int16_t> pcm(frames * 2);
            std::vector<long long> cost;
            cost.reserve(5 * frames / n);
            unsigned active = 0;
            for (int pass = 0; pass < 6; pass++) {
                assert(configure(take.media, take.rich, take.tone, take.send));
                play_phrase();
                for (unsigned frame = 0; frame < frames; frame += n) {
                    auto start = Clock::now();
                    auto *p = process(n);
                    auto end = Clock::now();
                    if (pass)
                        cost.push_back(
                            std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count());
                    active = std::max(active, measure(0));
                    std::copy_n(p, n * 2, &pcm[2 * frame]);
                }
                assert(!measure(0) && !measure(4) && !measure(5));
                if (reference.empty())
                    reference = pcm;
                assert(reference == pcm);
            }
            int peak = 0;
            double power = 0;
            for (auto x : pcm) {
                peak = std::max(peak, std::abs(int(x)));
                power += double(x) * x;
            }
            assert(peak > 0 && peak < 32767);
            auto crc = mmb1::crc32(reinterpret_cast<const uint8_t *>(pcm.data()), pcm.size() * 2);
            fprintf(results, "%s,%u,%u,%08x,%d,%.2f,%u,%u,%u,%u,%u,%u\n", take.name, n, frames, crc, peak,
                    sqrt(power / pcm.size()), measure(1), measure(2), active, measure(3), measure(4),
                    measure(5));
            std::sort(cost.begin(), cost.end());
            fprintf(times, "%s,%u,%zu,%lld,%lld,%lld\n", take.name, n, cost.size(), cost[cost.size() / 2],
                    cost[99 * cost.size() / 100], cost.back());
            if (n == 48) {
                char path[80];
                snprintf(path, sizeof path, "build-r99/%s.s16le", take.name);
                auto *file = fopen(path, "wb");
                assert(file && fwrite(pcm.data(), sizeof(int16_t), pcm.size(), file) == pcm.size());
                fclose(file);
            }
        }
    }
    fclose(results);
    fclose(times);
}
#endif
