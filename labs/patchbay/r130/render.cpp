// R130 offline instrument. The integration uses only reflections.hpp.
// Emit one private block for native comparison and the WASM workbench.
#include "rig.hpp"
#include "music.hpp"
#include <new>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#include <chrono>
#include <cstdio>
#define API extern "C"
#endif

namespace {
using namespace rehearsal;
constexpr uint8_t bankData[] = {
#include "bank.inc"
};
struct Event {
    uint32_t frame;
    uint8_t part, source, status, key, value;
};
constexpr Event score[] = {
#include "score.inc"
};
constexpr unsigned blocks = 16000, batch = 50;
enum Take : unsigned { Bypass, Echo, Harmony, Loss };
enum Channel { Left, Right, Solo, Main, Charlie, Bravo, Halo, Plus, Minus, Fold, Recovered, Leak, Channels };
struct Row {
    int16_t pcm[Frames][Channels];
    uint16_t status, result, boot, rev, active, strikes, haloHits, heard;
};
static_assert(sizeof(Row) == 1168);
struct Local {
    uint16_t active, strikes, haloHits;
    int16_t reed[Frames], rhythm[Frames], halo[Frames];
};

struct Player {
    Bus bus;
    live::Music music;
    mmb1::Bank bank{};
    r99::Player answer;
    Local local[8]{};
    unsigned take = 0, cursor = 0, block = 0;
    int16_t lastRight = 0, lastBase = 0;
    bool started = false;

    bool source(unsigned n, Stereo &reed, Batch &notes) {
        if (n >= blocks)
            return true;
        const unsigned at = n * Frames;
        auto &slot = local[n % 8];
        unsigned h = cursor;
        while (cursor < sizeof(score) / sizeof(Event) && score[cursor].frame < at + Frames) {
            const Event &e = score[cursor++];
            if (e.frame < at)
                return false;
            uint8_t offset = uint8_t(e.frame - at);
            if (e.part == 8) {
                if (take >= Harmony && !notes.append({offset, 2, 1, 3, e.status, e.key, e.value}))
                    return false;
            } else if (e.part != 9) {
                // Keep a grid note on its own patch input through the live pedal.
                const int src = e.source == 1 ? live::Music::source(2, e.part) : live::Music::direct + e.part;
                const uint8_t pitch = e.part ? e.key : live::kitRoot + e.key;
                if (!music.enqueue(src, {offset, e.status, pitch, e.value}))
                    return false;
            }
        }
        Stereo stems;
        music.render(stems.pcm, Frames);
        for (unsigned i = 0; i < Frames; ++i) {
            while (h < cursor && score[h].frame == at + i) {
                const auto &e = score[h++];
                if (e.part == 9) {
                    if (e.value) {
                        if (!answer.strike({r117::D, 616}, 5, mmb1::halo, e.key, e.value, 0, 0))
                            return false;
                    } else
                        answer.release(0);
                }
            }
            int parts[8]{};
            answer.mix<1>(parts);
            if (!fits(parts[5]))
                return false;
            const auto v = stems.pcm[2 * i], backing = stems.pcm[2 * i + 1];
            if (v < -dryLimit || v > dryLimit || backing <= -21000 || backing >= 21000)
                return false;
            // Keep the concert mono strip and the local backing on the same timeline.
            reed.pcm[i * 2] = reed.pcm[i * 2 + 1] = slot.reed[i] = v;
            slot.rhythm[i] = backing;
            slot.halo[i] = int16_t(parts[5]);
        }
        slot.haloHits = uint16_t(answer.hits[2]);
        return !notes.loss && !music.drops;
    }
    bool advanceBus(unsigned n, Fault fault = Fault::None) {
        Stereo reed;
        Batch notes{};
        const auto mode = take == Bypass ? Mode::Bypass : take == Echo ? Mode::Echo : Mode::Harmony;
        if (!source(n, reed, notes) || !bus.step(reed, notes, mode, fault))
            return false;
        // Worker and source are respectively three and six blocks ahead of the monitor.
        if (n >= Hop) {
            local[(n - Hop) % 8].active = uint16_t(bus.bravo.worker.active());
            local[(n - Hop) % 8].strikes = uint16_t(bus.bravo.worker.strikes);
        }
        return true;
    }
    bool begin(unsigned id) {
        if (id > Loss || mmb1::decode(bankData, sizeof bankData, bank) != mmb1::Error::ok ||
            !bank.find(mmb1::halo) || !bank.find(mmb1::reed) || !bus.begin(id + 1))
            return false;
        take = id;
        music.init();
        music.attacks.bind(&bank);
        answer.bind(&bank);
        // Use the two existing monitor channels as independent mono stems.
        // No local delays, no double render. X/Y sends remain empty.
        auto &song = music.song;
        song.master = 20;
        song.audio.wet[3] = song.audio.wet[4] = 0;
        for (auto &s : song.strip)
            s.pan = 127;
        song.strip[2].pan = 0;
        song.strip[2].tone = 86;
        for (unsigned n = 0; n < 2 * Hop; ++n)
            if (!advanceBus(n))
                return false;
        return started = true;
    }
    bool step(Row &row) {
        const auto n = block++;
        // Fault positions are relative to the aligned music heard at A.
        auto fault = Fault::None;
        if (take == Loss) {
            if (n == 8642)
                fault = Fault::Frame;
            if (n == 14040)
                fault = Fault::Payload;
            if (n == 14080)
                fault = Fault::Reboot;
        }
        if (!advanceBus(n + 2 * Hop, fault))
            return false;
        auto &m = bus.mix;
        const auto &p = bus.monitor;
        auto &slot = local[n % 8];
        row = {};
        row.status = uint16_t(bus.status);
        row.result = uint16_t(bus.received);
        row.boot = uint16_t(bus.rack.read().boot.id[2]);
        row.rev = uint16_t(bus.rack.read().revision);
        row.active = slot.active;
        row.strikes = slot.strikes;
        row.haloHits = slot.haloHits;
        row.heard = m.report.heard;
        Stereo stereo;
        for (unsigned i = 0; i < Frames; ++i) {
            auto &o = row.pcm[i];
            if (!m.dryValid || slot.reed[i] != m.main.pcm[2 * i] || slot.reed[i] != m.main.pcm[2 * i + 1])
                return false;
            o[Left] = p.pair.pcm[i * 2];
            o[Right] = p.pair.pcm[i * 2 + 1];
            o[Solo] = p.solo[i];
            const int main = int(m.main.pcm[2 * i]) + slot.rhythm[i];
            if (!fits(main))
                return false;
            o[Main] = int16_t(main);
            o[Charlie] = m.charlie.pcm[2 * i];
            o[Bravo] = int16_t(m.bravo.pcm[2 * i] / 2);
            o[Halo] = slot.halo[i];
            if (!encode(o[Main], o[Halo], o[Plus], o[Minus]))
                return false;
            stereo.pcm[i * 2] = o[Plus];
            stereo.pcm[i * 2 + 1] = o[Minus];
            o[Recovered] = side(o[Plus], o[Minus]);
            // Compare against a backing-only fold with the SAME one-frame delay.
            // This excludes the backing's own timing error from the Halo residue.
            const auto residual = mono(o[Plus], lastRight) - mono(o[Main], lastBase);
            if (!fits(residual))
                return false;
            o[Leak] = int16_t(residual);
            lastRight = o[Minus];
            lastBase = o[Main];
        }
        r120::route(stereo, r120::Matrix::Mix);
        for (unsigned i = 0; i < Frames; ++i) {
            auto &o = row.pcm[i];
            o[Fold] = stereo.pcm[i * 2];
            if (o[Fold] != o[Main] || stereo.pcm[i * 2 + 1] != o[Main] || o[Halo] != o[Recovered])
                return false;
        }
        return true;
    }
    bool stop() {
        started = false;
        music.quiet();
        music.panic = true;
        answer.panic();
        bus.stop();
        Stereo after;
        music.render(after.pcm, Frames);
        for (auto v : after.pcm)
            if (v)
                return false;
        for (auto v : bus.mix.main.pcm)
            if (v)
                return false;
        for (auto v : bus.monitor.solo)
            if (v)
                return false;
        return !bus.bravo.worker.active() && !music.attacks.active() && !answer.active() &&
               bus.rack.muted() && bus.gate.muted();
    }
};
Player player;
Row rows[batch];
} // namespace
API int begin_take(unsigned take) {
    player.~Player();
    new (&player) Player();
    return player.begin(take);
}
API const Row *advance(unsigned count) {
    if (!player.started || !count || count > batch || count > blocks - player.block)
        return nullptr;
    for (unsigned i = 0; i < count; ++i)
        if (!player.step(rows[i])) {
            player.stop();
            return nullptr;
        }
    return rows;
}
API int silence() { return player.stop(); }
#ifndef __EMSCRIPTEN__
int main(int argc, char **argv) {
    using namespace std::chrono;
    if (argc != 2 || *argv[1] < '0' || *argv[1] > '3' || !begin_take(*argv[1] - '0'))
        return 1;
    int64_t worst = 0, total = 0;
    unsigned at = 0, slow = 0;
    for (unsigned k = 0; k < blocks; k++) {
        const auto start = steady_clock::now();
        auto *row = advance(1);
        auto ns = duration_cast<nanoseconds>(steady_clock::now() - start).count();
        if (ns > worst)
            worst = ns, at = k;
        total += ns;
        slow += ns >= 1000000;
        if (!row || std::fwrite(row, sizeof(Row), 1, stdout) != 1) {
            std::fprintf(stderr, "Render failed at block %u, source peak %d, drops %u\n", k,
                         player.music.peak[0], player.music.drops);
            return 2;
        }
    }
    auto &b = player.bus.bravo.worker;
    std::fprintf(stderr, "%u,%lld,%lld,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n", player.take,
                 (long long)total / blocks, (long long)worst, at, slow, player.music.drops,
                 player.music.attacks.hits[2], player.music.attacks.steals, b.strikes, b.steals, b.losses,
                 player.answer.hits[2], player.answer.steals);
    if (!silence() || advance(1))
        return 3;
}
#endif
