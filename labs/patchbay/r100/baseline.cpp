// The pre-integration 7abeff1 Panel and the original R101 loss paths.
#include "panel.hpp"
#ifdef APC_LIVE_SAMPLES
#include "player.hpp"
#endif
#include <cassert>
#include <cstdio>

int active(const live::Panel &p) {
    int held = 0;
    for (auto &v : p.m.voice)
        held += v.held && v.key == 62 && v.tr == 2;
    return held;
}
int main() {
    int16_t pcm[96]{};
#ifdef APC_LIVE_SAMPLES
    r101::Digital io;
    r97::Speaker<r101::Digital> sink(io);
    static r101::Player player(sink);
    player.init();
    auto &p = player.p;
    // R101 on the frozen input. An attached APC gets the direct inputs.
    auto apc = [&](uint8_t cable, uint8_t status, uint8_t key, uint8_t velocity, bool play = false) {
        player.dispatch({r96::Origin::Apc, cable, status, key, velocity, play, 0, 17, 0});
    };
    p.setPage(live::Device);
    apc(1, 144, 91, 127, true);
    apc(0, 144, 62, 95);
    player.render(pcm);
    int before = active(p);
    player.retire(r96::Origin::Apc, 17);
    int after = active(p);
    assert(before == 2 && after == 1);
    sink.panic();
    assert(player.service());
    assert(!p.m.attacks.active() && !p.m.seq.transport().playing && p.m.panic);
    assert(p.m.seq.voices() == 4 && p.m.seq.scheduled() == 4);
    std::printf("R101,D4s=%d->%d,panic=%d,voicesAfterPanic=%d,scheduledAfterPanic=%d\n",
                before, after, p.m.panic, p.m.seq.voices(), p.m.seq.scheduled());
#else
    static live::Panel p;
    p.init();
    p.setPage(live::Device);
    p.event(1, 144, 91, 127);
    p.event(0, 144, 62, 95);
    p.m.render(pcm, 48);
    int before = active(p);
    p.lost(); // resetKeys() and pico.cpp's releases counter
    int after = active(p);
    assert(before == 2 && after == 0 && p.m.seq.transport().playing);
    p.event(1, 144, 98, 127);
    p.event(1, 144, 81, 127);
    assert(p.m.panic);
    p.event(1, 128, 81, 0);
    p.event(1, 128, 98, 0);
    p.event(1, 144, 93, 127);
    assert(!p.m.panic && p.m.recording && p.m.seq.transport().playing);
    std::printf("7abeff1,D4s=%d->%d,panicAfterRecord=%d,playingAfterRecord=%d\n",
                before, after, p.m.panic, p.m.seq.transport().playing);
#endif
}
