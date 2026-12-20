#include "pool.hpp"
#include "phrase.hpp"
#include "workspace.hpp"
using namespace r35;
alignas(1024) uint8_t r35::arena[Pages * Page] __attribute__((section(".arena")));
alignas(dsp::PoolTrial) uint8_t workspace[sizeof(dsp::PoolTrial)];
Pool pool;
#define API extern "C" __attribute__((section(".hostAPI"), used))
API unsigned start35(unsigned expected, unsigned kit) {
    auto r = pool.open(reinterpret_cast<const uint8_t *>(0x10000000),
                       reinterpret_cast<const Directory *>(0x10010000), expected, kit);
    if (r == Ok)
        new (workspace) dsp::PoolTrial{};
    return r;
}
API unsigned change35(unsigned roots, unsigned unavailable) { return pool.select(roots, unavailable); }
API unsigned compact35() { return pool.compact(); }
API unsigned park35(unsigned play) {
    pool.running = play;
    return Ok;
}
// Fillers stand for other page-owning data. The harness verifies all their bytes.
API unsigned reserve35(unsigned id, unsigned n) { return pool.reserve(id, n); }
API unsigned info35(unsigned field) {
    switch (field) {
    case 0:
        return sizeof pool;
    case 1:
        return sizeof workspace;
    case 2:
        return pool.roots;
    case 3:
        return pool.loaded;
    case 4:
        return pool.moved;
    case 5:
        return pool.patched;
    default:
        return 0;
    }
}
struct BlockResult {
    int32_t sum[32];
    Phrase after;
};
BlockResult capture[160];
Phrase phrase;
API unsigned perform35(unsigned root, unsigned first, unsigned n) {
    if (!pool.running || root >= Targets || !pool.bound[root].entry || first >= 160 || n > 160 - first)
        return BadRequest;
    if (!first)
        phrase.reset();
    for (unsigned k = first; k < first + n; k++) {
        auto &row = capture[k];
        row = {};
        if (pool.bound[root].call(phrase.op, phrase.env, phrase.gate(k), row.sum, workspace) != 32)
            return BadImage;
        row.after = phrase;
    }
    return Ok;
}
unsigned fault35;
void invoke35(Word35 *op, unsigned &env, bool down, int32_t *sum) {
    if (pool.bound[0].call(op, env, down, sum, workspace) != 32)
        fault35++;
}
#include "score.hpp"
spread::Score score;
spread::Voice bank[30];
int16_t audio[spread::Slots * spread::Frames];
API unsigned solo35(unsigned first, unsigned count) {
    using namespace spread;
    if (!pool.running || !pool.bound[0].entry || first >= Slots || count > Slots - first)
        return BadRequest;
    score.routes.width = 10;
    for (unsigned k = first; k < first + count; k++) {
        int32_t sum[Frames]{};
        if (k >= Hop) {
            unsigned t = k - Hop;
            score.step(t);
            for (unsigned i = 0; i < 30; i++)
                bank[i].play(score.routes.slot[i], curve(t), sum);
        }
        for (unsigned i = 0; i < Frames; i++)
            audio[k * Frames + i] = mm::pcm(sum[i]);
    }
    return fault35 ? BadImage : Ok;
}
