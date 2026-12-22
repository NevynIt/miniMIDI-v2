// Eight seconds of APC Live, evaluated one real 48-frame block at a time.
// The UI displays the private post-master PCM, gates and delivered lamp packets.
#include "rig.hpp"
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#include <chrono>
#include <cstdio>
#define API extern "C"
#endif

namespace {
using namespace trial;
struct Row {
    Stereo pcm;
    uint16_t lamps[55];
    Byte key[4], down, pedals, online, samples, focus, page, scene, pending;
    Byte status, stale, overflow, rejected, denied, session[3];
    uint16_t writes;
};
static_assert(sizeof(Row) == 324 && offsetof(Row, key) == 302);
constexpr unsigned length = 8000, batch = 50;
enum Choice { Unplug, Guest, Pc, Overflow, Legacy, Panic };
Rig rig;
Row rows[batch]{};
unsigned choice;
u32 prior = 0;
Origin lost;
constexpr Byte notes[] = {62, 65, 69};
void silence() {
    auto &r = rig;
    if (r.host.online(A)) {
        r.press(98, true);
        r.press(81, true);
        r.press(81, false);
        r.press(98, false);
    } else {
        r.sink.panic(); // independent emergency control with no panel present
    }
    r.drain();
}
void scene() {
    auto &r = rig;
    const auto k = r.block;
    if (r.m.panic) {
        if (k == 2125)
            r.tap(93);
        return;
    }
    if (!k) {
        r.page(live::Device);
        r.tap(91);
    }
    for (auto o : {A, G, P}) {
        if (k == 125 + 250 * slot(o)) {
            r.pedal(o, true);
            r.key(o, notes[slot(o)], 90);
        }
        if (k == 1000)
            r.key(o, notes[slot(o)], 0);
    }
    if (k == 750)
        r.tap(live::coord(5));
    if (k == 825) {
        r.page(live::Scenes);
        r.tap(83);
    }
    if (k == 950)
        r.page(live::Mixer);
    if (k == 1500) {
        prior = r.host.session(lost);
        if (choice == Panic) {
            silence();
        } else if (choice == Legacy) {
            r.p.lost(); // the exact global reset used at 7abeff1
        } else {
            r.key(lost, 88, 123);
            r.pedal(lost, false);
            if (choice == Overflow) {
                for (int j = 0; j < 30; ++j)
                    r.key(A, 77, 95);
                r.offer(prior, 0, 128, 62, 0); // exceeds APC's 32-event allowance
            } else {
                r.detach(lost);
            }
            if (lost == A)
                for (auto &value : r.bus.lights)
                    value = {};
        }
    }
    if (k == 2500)
        for (auto o : {A, G, P})
            if (r.host.online(o))
                r.pedal(o, false);
    if (k == 2750 && choice != Legacy && choice != Overflow)
        r.mount(lost);
    if (k == 3000) {
        r.page(live::Device);
        r.tap(live::coord(2));
        r.key(lost, notes[slot(lost)], 102);
    }
    if (k == 3125 && choice != Legacy) {
        r.offer(prior, 0, 128, notes[slot(lost)], 0);
        r.offer(prior, 0, 176, 64, 127);
    }
    if (k == 3750)
        r.key(lost, notes[slot(lost)], 0);
    // Each keyboard plays again after the cable test. No attack on remount.
    if (k >= 4000 && k < 7500) {
        constexpr Byte line[] = {65, 69, 72, 74, 72, 69, 65};
        const auto beat = (k - 4000) / 500;
        const auto o = Origin(beat % 3);
        if (k % 500 == 0)
            r.key(o, line[beat], 72 + beat * 5);
        if (k % 500 == 375)
            r.key(o, line[beat], 0);
    }
    if (k == 7750)
        r.tap(81);
}
void step(Row &row) {
    auto &r = rig;
    scene();
    r.run();
    r.lampsOnce();
    row = {};
    memcpy(row.pcm, r.pcm, sizeof r.pcm);
    auto &m = r.m;
    for (const auto &v : m.voice) {
        if (!v.held || v.tr != 2)
            continue;
        int role = v.src == 6 ? 3 : v.src == 14 || !v.src ? 0 : v.src == 1 ? 1 : v.src == 2 ? 2 : -1;
        if (role < 0)
            continue;
        row.key[role] = v.key;
        if (v.down)
            row.down |= 1u << role;
    }
    for (auto o : {A, G, P}) {
        row.session[slot(o)] = Byte(r.host.session(o));
        if (r.host.online(o))
            row.online |= flag(o);
        if (m.pedal[keySource(o)])
            row.pedals |= flag(o);
        row.overflow += Byte(r.host.count[slot(o)].drops);
    }
    if (row.online & 1)
        for (int j = 0; j < 55; ++j) {
            auto &light = r.bus.lights[live::noteAt(j)];
            row.lamps[j] = uint16_t(light[1] << 8 | light[3]);
        }
    row.writes = uint16_t(r.bus.writes);
    row.samples = Byte(m.attacks.active());
    row.focus = Byte(r.p.t);
    row.page = Byte(r.p.page);
    row.scene = Byte(m.seq.head(2).slot);
    row.pending = Byte(m.seq.head(2).pending == 1);
    row.status = Byte(m.seq.transport().playing | (m.panic << 1) | (m.recording << 2) | ((m.drops > 0) << 3));
    row.stale = Byte(r.host.stale.load());
    row.rejected = Byte(r.host.rejected);
    row.denied = Byte(r.x.rejected);
}
} // namespace

API int begin_take(unsigned mode) {
    if (mode > Panic)
        return 0;
    rig.~Rig();
    new (&rig) Rig();
    rig.init(true);
    choice = mode;
    lost = mode == Guest ? G : mode == Pc ? P : A;
    prior = 0;
    auto &m = rig.m;
    // A real long first Reed gate makes the same-pitch overlap visible.
    // Keep APC Live's original drums, bass, pad and following scene.
    for (int j = 1; j < 16; ++j) {
        m.song.clip[2][0].steps[j] = {};
        m.sync(2, 0, j);
    }
    auto update = m.seq.update(m.ids[2][0][0], {0, 15 * mini::step, mini::Midi::note(62, 83, 2, 0)});
    return update && rig.x.bank && !m.drops;
}
API const Row *advance(unsigned count) {
    if (!count || count > batch || count > length - rig.block)
        return nullptr;
    for (unsigned j = 0; j < count; ++j)
        step(rows[j]);
    return rows;
}
API int panic_now() {
    if (!rig.m.panic)
        silence();
    rig.x.render(rig.pcm);
    return rig.quiet() && rig.m.panic;
}
API int try_record() {
    if (!rig.m.panic)
        return 0;
    if (rig.host.online(A))
        rig.tap(93);
    else {
        rig.midi(P, 1, 144, 93, 127);
        rig.midi(P, 1, 128, 93);
    }
    rig.drain();
    rig.x.render(rig.pcm);
    return rig.quiet() && rig.m.panic;
}
#ifndef __EMSCRIPTEN__
int main(int argc, char **argv) {
    using namespace std::chrono;
    if (argc != 2 || *argv[1] < '0' || *argv[1] > '5' || !begin_take(*argv[1] - '0'))
        return 1;
    int64_t worst = 0;
    unsigned at = 0, slow = 0;
    for (unsigned k = 0; k < length; ++k) {
        const auto start = steady_clock::now();
        auto *row = advance(1);
        auto ns = duration_cast<nanoseconds>(steady_clock::now() - start).count();
        if (ns > worst) {
            at = k;
            worst = ns;
        }
        slow += ns >= 1000000;
        if (!row || std::fwrite(row, sizeof(Row), 1, stdout) != 1)
            return 2;
    }
    std::fprintf(stderr, "%u,%u,%lld,%u,%u\n", choice, length, (long long)worst, at, slow);
    if (!panic_now() || !try_record())
        return 3;
}
#endif
