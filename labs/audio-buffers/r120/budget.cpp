// Link study only. The linker retains this symbol, the player never calls
// it. Price one complete checker, two packet queues and one bridge consumer.
#include "drift.hpp"
#include "fixture.hpp"
#include "load.hpp"
#include "pico.hpp"

using namespace r120;
namespace {
Bus<Role::A> transport;
fixture::Station<Role::A> panel;
fixture::Load haloLoad;
Elastic r120Ingress, r120Egress;
} // namespace
extern "C" bool r120_budget(uint32_t take, int16_t *playback, int16_t *capture) {
    if (!transport.init())
        return false;
    panel.begin(take);
    haloLoad.begin(take);
    if (!transport.arm(16000, [](unsigned k, Wire &tx) { panel.prime(k, tx); }))
        return false;
    r120Ingress.write(playback, r120Ingress.packet(false));
    transport.poll([](uint32_t k, const Wire *a, const Wire *b, const Wire *c, Wire *tx) {
        panel.step(k, a, b, c, tx);
        Batch events;
        Stereo s;
        bridge(Role::A, Input(c, panel.plan.peer(Role::C), k), Matrix::Straight, s, events);
        r120Egress.write(s.pcm, Frames);
        r120Ingress.read(s.pcm, Frames);
        tx->put(Bridge, s);
        tx->seal();
    });
    haloLoad.poll(transport.timing.blocks, 16000);
    return r120Egress.read(capture, r120Egress.packet(true)) && !panel.report[2].bad;
}
