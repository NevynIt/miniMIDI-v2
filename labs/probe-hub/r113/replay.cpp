// Memory only. Use the pinned R105 player, Halo answer and R97 digital sink.
#include "model.hpp"
#include "player_view.hpp"
#include "answer.hpp"
#include <vector>

using namespace r113;
using r101::block;

struct Rig {
    r101::Digital port;
    r97::Speaker<r101::Digital> sink{port};
    r101::Ingress<r101::Digital> input{sink};
    r101::Player<r101::Digital> player{sink};
    r105::Answer delta;
    int16_t samples[2 * block]{};
    PlayerView view;
    model::Device display;
    unsigned ms = 0;

    // Same sequence as the renderer and R105's native rehearsal. A simulated
    // Delta with boot 52 responds between blocks, or drops all its replies.
    void tick(bool present = true, bool enabled = true, bool sim = false) {
        auto &m = player.p.m;
        player.service();
        player.score();
        delta.before(m);
        m.render(samples, block);
        delta.meters(m);
        int16_t mono[block];
        auto fold = r97::fold48(samples, mono, 32767);
        if (enabled)
            view.publish(player, delta, fold.peak, player.bank ? Bank::Flash : Bank::Synth);
        auto &wire = delta.wire;
        if (wire.state == r105::Exchange::Posted) {
            if (present)
                wire.packet = halo::compose(wire.packet, 52);
            wire.state = present ? r105::Exchange::Returned : r105::Exchange::Failed;
        }
        if (enabled)
            for (unsigned us = 0; us < 1000; us += 100)
                display.poll(ms * 1000 + us, view.read(false, sim));
        ++ms;
    }

    void button(uint8_t key, bool pressed) {
        r96::Event e{
            r96::Origin::Sim, 1, uint8_t(pressed ? 144 : 128), key, uint8_t(pressed ? 127 : 0), false, 0, 1,
            ms * 1000};
        auto ticket = input.observe(e);
        e.epoch = ticket.epoch;
        e.play = ticket.play;
        player.service();
        player.dispatch(e);
    }
};

static void rehearsal(const std::string &out, const char *name, model::Wire::Fault fault, bool enabled = true,
                      bool present = true) {
    Rig rig;
    auto &x = rig.player;
    auto &m = x.p.m;
    auto &d = rig.delta;
    auto &panel = rig.display;
    panel.bus.fault = fault;
    x.init();
    m.frames = 0xffff0000;
    d.enabled = true;
    assert(x.start(0));
    std::vector<int16_t> pcm;
    pcm.reserve(2 * r101::endFrame);
    for (unsigned f = 0; f < r101::endFrame; f += block) {
        rig.tick(present, enabled);
        pcm.insert(pcm.end(), rig.samples, rig.samples + 2 * block);
        if (rig.ms == 2300 && enabled) {
            auto v = rig.view.read(false, false);
            assert(v.mode == Mode::Show && v.apc == Panel::Off && v.bank == Bank::Flash);
            assert(v.delta == (present ? Delta::Link : Delta::Lost));
            assert(v.master == 83 && v.bpm == 120 && v.scene == 1);
            if (fault == model::Wire::None)
                panel.save(out + (present ? "/show.oled" : "/lost.oled"));
        }
    }
    assert(rig.ms == 16000);
    rig.tick(present, enabled);
    assert(!d.sounding && !d.held && !m.drops && !x.showing && x.completed == 1);
    assert(!m.seq.transport().playing && m.attacks.hits[1] == 109);
    auto bytes = reinterpret_cast<const uint8_t *>(pcm.data());
    unsigned crc = mmb1::crc32(bytes, pcm.size() * 2);
    if (present) {
        assert(d.asked == 1 && d.accepted == 1 && d.ons == 4 && d.offs == 4 && !d.faults);
        assert(crc == 0xcdca5ba3 && mmb1::crc32(bytes, 4 * 198000) == 0x1458f2f1);
        constexpr unsigned bars[] = {0x4f8af372, 0x8bc647ed, 0x35aad5d5, 0x157fa99e,
                                     0xdac74c78, 0x8b32d1e7, 0x6445e54f, 0x831ce6b8};
        for (unsigned i = 0; i < 8; ++i)
            assert(mmb1::crc32(bytes + i * 384000, 384000) == bars[i]);
    } else {
        assert(!d.ons && !d.offs && d.faults && crc == 0x2e57a821);
    }
    auto &s = panel.screen;
    assert(!enabled ? !s.writes : fault == model::Wire::None ? s.frames && !s.faults : !s.frames && s.faults);
    printf("%s: 16000 blocks, %08x, %u frames drawn, %u transfers, %u display faults.\n", name, crc, s.frames,
           s.writes, s.faults);
}

static void controls(const std::string &out) {
    Rig rig;
    auto &x = rig.player;
    auto &m = x.p.m;
    auto &d = rig.display;
    auto read = [&] { return rig.view.read(false, true); };
    auto play = [&] {
        rig.button(91, true);
        rig.button(91, false);
    };
    auto advance = [&](unsigned count) {
        while (count--)
            rig.tick(true, true, true);
    };
    x.init(mmb1::embedded, 42); // Truncated bank triggers real synth fallback.
    advance(300);
    assert(read().mode == Mode::Stop && read().bank == Bank::Synth && read().apc == Panel::Sim);
    assert(read().delta == Delta::Off && read().bpm == 112 && rig.view.read(true, true).apc == Panel::Live);
    d.matches(read());
    rig.delta.enabled = true;
    advance(300);
    assert(read().delta == Delta::Idle);
    play();
    advance(300);
    assert(read().delta == Delta::Tempo && read().mode == Mode::Play);
    m.launch(0, 2, true);
    x.p.event(1, 176, 55, 127); // one K8 detent
    advance(300);
    assert(read().scene == 6 && read().master == 80);
    while (!d.screen.settled() && rig.ms < 1300)
        advance(1);
    d.save(out + "/mix.oled");
    rig.button(98, true);
    rig.button(81, true);
    rig.tick(true, true, true);
    assert(read().mode == Mode::Panic && !read().peak && m.panic && !m.seq.transport().playing);
    assert(!x.start(rig.sink.stamp().epoch));
    play();
    advance(200);
    assert(m.panic && read().mode == Mode::Panic);
    d.matches(read());
    d.save(out + "/panic.oled");
    rig.button(81, false);
    rig.button(98, false);
    advance(100);
    assert(m.panic);
    play();
    rig.tick(true, true, true);
    assert(!m.panic && read().mode == Mode::Play && m.seq.transport().playing);
    advance(175);
    assert(d.screen.settled());
    uint8_t title[128];
    draw::Row{title}.paint(read(), 0);
    assert(std::equal(title, title + 128, d.bus.ram.begin()));
    puts("Synth fallback, APC SIM/ON, tempo gate, mixed scene, Shift + Stop, held Play refusal, fresh Play "
         "OK.");
}

// Fail the display while the first Halo note is held. Check that the actual
// player retires the note before any further successful I2C transfer.
static void panicWithStall() {
    Rig rig;
    auto &x = rig.player;
    auto &d = rig.delta;
    x.init();
    d.enabled = true;
    assert(x.start(0));
    for (unsigned f = 0; f < 204000; f += block)
        rig.tick();
    assert(d.ons == 1 && d.offs == 0 && !x.p.m.panic);
    rig.display.bus.fault = model::Wire::Stuck;
    rig.button(98, true);
    rig.button(81, true);
    rig.tick();
    assert(d.cancelled && d.offs == 1 && !d.held && !d.sounding);
    assert(!x.p.m.seq.transport().playing && rig.view.read(false, false).mode == Mode::Panic);
    for (unsigned i = 0; i < 10; ++i)
        rig.tick();
    assert(rig.display.screen.retrying() && rig.display.screen.timeouts == 1);
    rig.display.bus.fault = model::Wire::None;
    for (unsigned i = 0; i < 2300; ++i)
        rig.tick();
    rig.display.matches(rig.view.read(false, false));
    assert(x.p.m.panic && !x.start(rig.sink.stamp().epoch));
    puts("Panic at frame 204000 retired Halo within one block despite stalled display. Repaint OK.");
}

int main(int argc, char **argv) {
    assert(argc == 2);
    using W = model::Wire;
    rehearsal(argv[1], "Disabled", W::None, false);
    rehearsal(argv[1], "OLED", W::None);
    rehearsal(argv[1], "NACK", W::Absent);
    rehearsal(argv[1], "Stuck", W::Stuck);
    rehearsal(argv[1], "Missing Delta", W::None, true, false);
    controls(argv[1]);
    panicWithStall();
}
