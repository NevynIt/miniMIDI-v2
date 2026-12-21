// A 16-second offline fixture. The device integration needs rack.hpp and
// mix.hpp only. All workers below are local doubles with no hardware access.
#include "mix.hpp"
#include "music.hpp"
#include <algorithm>
#include <new>
#include <cstring>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#include <chrono>
#include <cstdio>
#define API extern "C"
#endif

namespace {
using namespace r117;
constexpr u8 bankImage[] = {
#include "bank.inc"
};
constexpr unsigned blocks = 16000, chunk = 50;
using Pair = int16_t[2 * frames];
constexpr Boots initial{{301, 402, 517, 616}};
// Synthetic admission envelopes, not processor benchmarks. The real caller
// supplies the totals and reserves for a transition on each participating board.
constexpr Fit fixture{{{344064, 475136, 764, 900, 2, 2},
                       {73728, 196608, 472, 900, 1, 1},
                       {81920, 196608, 350, 900, 1, 1},
                       {20480, 196608, 97, 900, 0, 0}}};
struct Row {
    u8 state[wire::stateBytes];
    u8 down, held, heard, missing, clips, drops, answer, notes;
    Pair dry, voice, echo, halo, main, print;
};
static_assert(sizeof(Row) == 1216);
Row rows[chunk]{};
u8 control[wire::cueBytes]{}, current[wire::stateBytes]{};
mmb1::Bank bank;

struct Send {
    Pair b{}, c{};
    u32 origin = 0, revision = 0, bBoot = 0, cBoot = 0;
};
struct Room {
    int16_t memory[9000 * 2]{};
    unsigned at = 0;
    void reset() {
        std::memset(memory, 0, sizeof memory);
        at = 0;
    }
    void process(const Pair &send, Pair &out, u8 program) {
        const unsigned length = program ? 9000 : 6000;
        for (unsigned j = 0; j < frames; j++) {
            const int l = memory[2 * at], r = memory[2 * at + 1];
            out[2 * j] = int16_t(r / 2);
            out[2 * j + 1] = int16_t(l * 3 / 4);
            memory[2 * at] = send[2 * j];
            memory[2 * at + 1] = send[2 * j + 1];
            if (++at == length)
                at = 0;
        }
    }
};
// The second part is a scored octave pluck on its own clocked steps. It
// does not synthesize an attack to chase any key already held on Alpha.
void bravo(u32 frame, Pair &out) {
    constexpr u32 increments[] = {52553019, 62496232, 78741067, 93639440}; // D5 F5 A5 C6
    constexpr u8 phrase[] = {0, 2, 1, 2, 3, 1, 2, 0};
    for (unsigned i = 0; i < frames; i++) {
        const u32 n = frame + i, step = n / 12000, age = n % 12000;
        const u32 phase = age * increments[phrase[step % 8]];
        int x = int((phase >> 19) & 8191) - 4096;
        x = 4096 - 2 * std::abs(x);
        const int env = std::min(int(age) * 42, 12000 - int(age));
        x = x * env / 12000;
        out[2 * i] = int16_t(x * (step % 2 ? 7 : 4) / 8);
        out[2 * i + 1] = int16_t(x * (step % 2 ? 4 : 7) / 8);
    }
}
enum Fault : unsigned {
    None = 0,
    NoA = A,
    NoB = B,
    NoC = C,
    NoD = D,
    ResetC = 16,
    LowRam = 17,
    BadLoop = 18,
    Old = 19
};
struct Test {
    live::Music music;
    r99::Player bells;
    Rack desk{initial};
    Boots live = initial;
    Room room{};
    Send pipe[hop]{};
    unsigned mode = 0;
    u32 k = 0, prepared = 0, renderedRevision = 1;
    Cue request{};
    unsigned scenario = 0;
    bool stopped = false;

    void init(unsigned choice) {
        mode = choice;
        music.init();
        music.song.tempo = 120;
        music.seq.tempo(120000);
        music.song.master = 36;
        music.song.strip[2].pan = 46;
        music.song.strip[2].tone = 87;
        music.song.strip[2].volume = 66;
        music.song.audio.wet[3] = music.song.audio.wet[4] = 0;
        music.attacks.bind(&bank);
        music.richReed = true;
        bells.bind(&bank);
    }
    void stop() {
        desk.panic();
        music.quiet();
        bells.panic();
        room.reset();
        for (auto &slot : pipe)
            slot = {};
        stopped = true;
    }
    Code propose(Cue q, unsigned fault) {
        auto fit = fixture;
        if (fault == LowRam)
            fit.board[0].limitBytes = 320000;
        if (fault == BadLoop)
            q.plan.fxFrom = C;
        if (fault == Old)
            --q.base;
        const bool duplicate = desk.read().request == q.id;
        auto code = desk.stage(q, k, fit);
        if (code == Code::waiting && !duplicate) {
            prepared = k;
            request = q;
            scenario = fault;
        }
        return code;
    }
    void arrange() {
        // One explicit edit per bar, 400 blocks of lead. Every boundary is
        // evaluated even when there is no UI or browser attached.
        if ((mode == 1 || mode == 2) && k % 2000 == 1600 && k < 14000) {
            constexpr u8 parts[] = {0, B, B | C, B | C | D, C | D, D, B | C | D, 0};
            constexpr u8 matrix[] = {9, 9, 6, 5, 1, 8, 9, 9};
            constexpr unsigned faults[] = {None, None, NoC, None, ResetC, NoD, LowRam, None};
            const u32 bar = (k + 400) / 2000;
            Plan p{parts[bar], matrix[bar]};
            p.room = bar >= 4;
            if (bar == 7)
                p.room = 0;
            propose({desk.read().request + 1, desk.read().revision, k + 400, live, p},
                    mode == 2 ? faults[bar] : None);
        }
        if (mode == 2 && (k == 7000 || k == 7200 || k == 8200)) {
            // The repair after reboot is an explicit new request.
            propose({desk.read().request + 1, desk.read().revision, k + 200, live, desk.read().live},
                    k == 7000   ? Old
                    : k == 7200 ? BadLoop
                                : None);
        }
        if (!desk.read().pending())
            return;
        for (u8 bit : {A, B, C, D}) {
            if (!(desk.read().need & bit) || (scenario == bit))
                continue;
            const auto sent = prepared + (request.when - prepared) * (1 + index(bit)) / 5;
            if (k != sent)
                continue;
            // Each simulated worker parses its own copy of the exact proposal.
            u8 offer[wire::cueBytes], result[wire::voteBytes];
            wire::encode(offer, request);
            Cue q{};
            Vote v{};
            if (!wire::decode(offer, sizeof offer, q))
                continue;
            wire::encode(result, respond(q, bit, live.id[index(bit)], fixture.board[index(bit)].check()));
            if (wire::decode(result, sizeof result, v))
                desk.ack(bit, v, k);
        }
        if (scenario == ResetC && k + 1 == request.when)
            ++live.id[2];
    }

    void alpha(Row &row) {
        // One D4 from physical Keys. A second D4 uses Live's independent
        // sequencer port 4+2. No calls to wire() or quiet() on route edits.
        const u32 begin = k * frames;
        auto event = [&](u32 frame, u8 source, u8 status, u8 key, u8 value) {
            if (frame >= begin && frame < begin + frames) {
                music.enqueue(source, {u8(frame - begin), status, key, value});
                ++row.notes;
            }
        };
        auto key = [&](u32 frame, u8 key, u8 v, u8 src = 0) { event(frame, src, 144, key, v); };
        key(28, 62, 83);
        key(40, 65, 68);
        key(47, 69, 72);
        key(48047, 62, 48, 6);
        key(240001, 62, 0, 6);
        key(383980, 65, 0);
        key(384012, 67, 63);
        key(384035, 72, 76);
        key(575956, 67, 0);
        key(575971, 72, 0);
        key(576028, 65, 66);
        event(696037, 0, 176, 64, 127);
        key(720001, 62, 0);
        key(720012, 65, 0);
        key(720037, 69, 0);
        event(738047, 0, 176, 64, 0);
        // Rhythm section rests for bars 5 and 6. No new attack in the break.
        if (begin % 6000 == 0 && (begin < 384000 || begin >= 576000) && begin <= 738000) {
            auto step = begin / 6000;
            constexpr u8 kick[] = {32, 64, 96, 127};
            constexpr u8 bass[] = {38, 38, 33, 36, 38, 38, 33, 36};
            if (step % 4 == 0) {
                key(begin, 36, kick[(step / 4) % 4], 4);
                key(begin + 19, bass[step / 16], 72, 5);
            }
            if (step % 4 == 2)
                key(begin + 34, 38, 48, 4);
            if (step % 8 == 4)
                key(begin + 11, 37, 62, 4);
            if (step % 4 == 3)
                key(begin + 47, bass[step / 16], 0, 5);
        }
        music.render(row.dry, frames);
        for (auto &v : music.voice)
            if (v.tr == 2 && v.key == 62 && (v.src == 0 || v.src == 6)) {
                const u8 bit = v.src == 0 ? 1 : 2;
                if (v.down)
                    row.down |= bit;
                if (v.held)
                    row.held |= bit;
            }
        for (auto &v : music.voice)
            if (v.down || v.held)
                row.notes += 16; // upper nibble counts all remaining melodic gates
        row.drops = std::min<u32>(255, music.drops);
    }
    void delta(Pair &output, Row &row) {
        // Programmed answer vectors stand in for the R104 mailbox only.
        // The accepted Halo waveform is rendered locally with R99 and R98.
        constexpr u8 answer[] = {72, 77, 81, 76};
        const u32 start = k * frames;
        for (unsigned i = 0; i < frames; i++) {
            const u32 n = start + i;
            if (n % 24000 == 6000 && n < 738000) {
                const u8 key = answer[(n / 24000) % 4];
                if (bells.strike({D, live.id[3]}, 5, mmb1::halo, key, 111))
                    row.answer = key;
            }
            int parts[8]{};
            bells.mix<1>(parts);
            output[2 * i] = int16_t(parts[5] * 5 / 8);
            output[2 * i + 1] = int16_t(parts[5]);
        }
    }
    void render(Row &row) {
        row = {};
        arrange();
        desk.begin(k, live);
        const auto &s = desk.read();
        if (s.revision != renderedRevision) {
            room.reset();
            bells.panic();
            renderedRevision = s.revision;
        }
        wire::encode(row.state, s);
        if (stopped) {
            ++k;
            return;
        }
        alpha(row);
        const Time time{17, k, 1};
        auto &pending = pipe[k % hop];
        Stem voice{pending.b, B, pending.bBoot, pending.revision, 17, k, pending.origin, 1};
        Stem echo{pending.c, C, pending.cBoot, pending.revision, 17, k, pending.origin, 1};
        Pair bell{};
        if (s.eligible & D)
            delta(bell, row);
        Stem halo{bell, D, live.id[3], s.revision, 17, k, k, 1};
        if (mode == 2) {
            if (k >= 6400 && k < 6404)
                echo.pcm = nullptr;
            if (k >= 6650 && k < 6654)
                voice.pcm = nullptr;
            if (k >= 6690 && k < 6694)
                --halo.boot;
        }
        if (accept(s, time, voice, B))
            std::memcpy(row.voice, voice.pcm, sizeof(Pair));
        if (accept(s, time, echo, C))
            std::memcpy(row.echo, echo.pcm, sizeof(Pair));
        if (accept(s, time, halo, D))
            std::memcpy(row.halo, halo.pcm, sizeof(Pair));
        Pair send{};
        auto m = mix48(desk, time, row.dry, voice, echo, halo, row.main, row.print, send);
        row.clips = u8(m.mainClips + m.printClips);
        row.heard = m.heard;
        row.missing = m.missing;
        pending = {};
        if (s.eligible & B)
            bravo(k * frames, pending.b);
        if (s.eligible & C)
            room.process(send, pending.c, s.live.room);
        pending.origin = k;
        pending.revision = s.revision;
        pending.bBoot = live.id[1];
        pending.cBoot = live.id[2];
        ++k;
    }
};
Test session;
} // namespace
API int start_take(unsigned take) {
    if (take > 3 || mmb1::decode(bankImage, sizeof bankImage, bank) != mmb1::Error::ok)
        return 0;
    new (&session) Test();
    session.init(take);
    return 1;
}
API const u8 *read_state() {
    wire::encode(current, session.desk.read());
    return current;
}
API u8 *request_ptr() { return control; }
API unsigned issue(unsigned fault) {
    Cue c{};
    if (!wire::decode(control, sizeof control, c))
        return unsigned(Code::invalid);
    session.mode = 3;
    return unsigned(session.propose(c, fault));
}
API void panic_now() { session.stop(); }
API const Row *advance(unsigned count) {
    if (count > chunk || count > blocks - session.k)
        return nullptr;
    for (unsigned i = 0; i < count; i++)
        session.render(rows[i]);
    return rows;
}
#ifndef __EMSCRIPTEN__
// Host elapsed time including scheduling, never an Arm admission figure.
// Measure a single block. Hash its output outside the timed interval.
static int timing() {
    using namespace std::chrono;
    std::puts("take,blocks,medianNs,p99Ns,worstNs,worstBlock,atLeast1ms,checksum");
    for (unsigned take = 0; take != 3; ++take) {
        if (!start_take(take))
            return 1;
        int64_t elapsed[blocks]{};
        u32 checksum = 0, slow = 0, worst = 0;
        for (u32 k = 0; k < blocks; ++k) {
            const auto before = steady_clock::now();
            const auto *p = advance(1);
            elapsed[k] = duration_cast<nanoseconds>(steady_clock::now() - before).count();
            if (!p)
                return 2;
            if (elapsed[k] > elapsed[worst])
                worst = k;
            slow += elapsed[k] >= 1000000;
            const auto *bytes = reinterpret_cast<const u8 *>(p);
            for (size_t j = 0; j < sizeof(Row); ++j)
                checksum = checksum * 33u + bytes[j];
        }
        std::sort(elapsed, elapsed + blocks);
        std::printf("%u,%u,%lld,%lld,%lld,%u,%u,%08x\n", take, blocks,
                    (long long)elapsed[blocks / 2], (long long)elapsed[blocks * 99 / 100 - 1],
                    (long long)elapsed[blocks - 1], worst, slow, checksum);
    }
    return 0;
}
int main(int argc, char **argv) {
    if (argc == 2 && !std::strcmp(argv[1], "--timing"))
        return timing();
    if (argc != 2 || *argv[1] < '0' || *argv[1] > '2' || !start_take(unsigned(*argv[1] - '0')))
        return 1;
    for (unsigned at = 0; at < blocks; at += chunk) {
        auto p = advance(chunk);
        if (!p || std::fwrite(p, sizeof(Row), chunk, stdout) != chunk)
            return 2;
    }
    panic_now();
    if (session.desk.read().pending() || !session.desk.muted())
        return 3;
}
#endif
