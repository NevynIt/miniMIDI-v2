#include "band.hpp"
#include "mini/sequencer.hpp"
#include "patchbay/engine.hpp"
#include "dsp/vm.hpp"
#include "grooves.hpp"
#include "editor.hpp"
#include "command.hpp"
namespace band {
namespace {
constexpr uint8_t bytes[] = {
#include "HARMONY.DSP.inc"
};
dsp::VM* chord;
patchbay::Engine rig;
void outputEvent(void*, const mini::Output&);
mini::Sequencer seq({nullptr, outputEvent});
using namespace mini;
constexpr unsigned defaults[] = {1, 2, 4, 4, 4, 4, 2, 1, 2, 1};
unsigned routes[10];
unsigned song = 1, errors, arp, minor, harmony;
bool needsRelease;

void harmonize(void*, patchbay::Block& b, unsigned, float) {
    if (!b.count)
        return;
    chord->incoming.clear();
    for (unsigned i = 0; i < b.count; i++) {
        auto e = b.events[i];
        if (e.attack() || e.release())
            chord->incoming.append({e.status, e.a, e.b, 3, 1});
        else if ((e.status & 240) == 176 && e.a == 1) {
            minor = e.b;
            chord->midi(1, minor);
        }
    }
    chord->begin(1);
    b.count = 0;
    if (!chord->run() || chord->outgoing.dropped) {
        ++errors;
        needsRelease = true;
        return;
    }
    for (unsigned i = 0; i < chord->outgoing.count; i++) {
        auto m = chord->outgoing.get(i);
        if (!m.valid(1) || m.status >= 240 || !b.push({0, m.status, m.data1, m.data2})) {
            ++errors;
            needsRelease = true;
            return;
        }
    }
}

bool wire() {
    auto& w = rig.edit();
    w.count = 0;
    for (unsigned i = 0; i < 10; i++)
        for (unsigned j = 0; j < 5; j++)
            if ((routes[i] >> j) & 1)
                if (w.set({uint8_t(i), uint8_t(j + 10)}, true) != patchbay::Error::ok)
                    return false;
    w.chains[0] = patchbay::Chain{};
    if (harmony)
        w.chains[0].add({patchbay::Kind::midi, harmonize});
    return rig.submit() == patchbay::Error::ok;
}

void resetInsert() {
    chord->reset();
    if (minor)
        chord->midi(1, minor);
    needsRelease = false;
}

void route(uint8_t source, Midi m) {
    // One instant per tick. The sequencer supplies the order, including
    // releases immediately preceding a second strike at the same time.
    if (rig.begin(1) != patchbay::Error::ok) {
        ++errors;
        return;
    }
    rig.send(source, {0, m.status, m.a, m.b, m.source});
    rig.run();
    if (needsRelease) {
        resetInsert();
        release();
        return;
    }
    for (unsigned i = 0; i < 5; i++) {
        const auto& b = rig.block(i + 10);
        for (unsigned j = 0; j < b.count; j++) {
            auto e = b.events[j];
            if (i == 2 && !e.attack())
                continue;
            output(i, {uint8_t(i + 1), uint8_t(e.status >> 4), e.status, e.a, e.b});
        }
    }
}

bool clearing;
void outputEvent(void*, const Output& o) {
    if (!clearing && o.port != Port::Cue)
        route(2 + o.track, o.midi);
}
void clearVoices() {
    clearing = true;
    seq.panic();
    clearing = false;
    resetInsert();
    release();
}
} // namespace

bool init() {
    auto loaded = dsp::load(bytes, sizeof bytes);
    if (!loaded)
        return false;
    chord = new dsp::VM(std::make_shared<const dsp::Program>(std::move(loaded.program)), 48000);
    auto from = rig.node(), to = rig.node();
    for (int i = 0; i < 15; i++) {
        bool in = i < 10;
        rig.port(in ? from : to, in ? patchbay::Side::source : patchbay::Side::sink, patchbay::Kind::midi,
                 in ? "Source" : "Destination");
    }
    std::copy_n(defaults, 10, routes);
    demo::load(seq, song);
    return wire() && !seq.stats().overflow && chord->trace().fault == dsp::Fault::None;
}

void input(engine::Midi m) {
    duet::UsbWindow pump;
    if (m.port < 1 || m.port > 2 || m.data1 > 127 || m.data2 > 127 || m.cin != (m.status >> 4))
        return;
    Midi msg{m.status, m.data1, m.data2, m.port};
    if (msg.on() || msg.off()) {
        seq.input(Input::Record, msg);
        if (arp && m.port == 1) {
            seq.input(Input::Arp, msg, arp - 1);
            return;
        }
    } else if (m.cin == 11 && m.data1 == 1 && m.port == 1 && harmony) {
        // CC1 must also pass through the insert while a chord is held.
    } else {
        if (m.cin == 11 && (m.data1 == 120 || m.data1 == 123)) {
            resetInsert();
            release();
        }
        // Controllers, program changes and the APC panel address the rack
        // directly, independent of how the notes have been patched.
        output(m.port - 1, m);
        return;
    }
    route(m.port - 1, msg);
}
void advance(unsigned milliseconds) {
    duet::UsbWindow pump;
    seq.advance(48 * milliseconds);
}
void stop() {
    duet::UsbWindow pump;
    clearVoices();
    arp = 0;
}
bool scoreEdit(const char* line, char* reply, unsigned capacity) {
    duet::UsbWindow pump;
    return score::handle(seq, line, reply, capacity);
}
bool command(const char* line, bool& ok) {
    duet::UsbWindow pump;
    unsigned a[3] = {};
    auto& x = a[0];
    auto& y = a[1];
    auto& z = a[2];
    ok = true;
    if (mm::match(line, "audio", a, 2) && x < 6 && y < 4)
        audioRoute(x, y);
    else if (!strcmp(line, "start"))
        seq.play();
    else if (!strcmp(line, "halt"))
        stop();
    else if (mm::match(line, "song", a, 1) && x <= 5) {
        stop();
        song = x;
        demo::load(seq, song);
        ok = !seq.stats().overflow;
    } else if (mm::match(line, "tempo", a, 1))
        ok = x >= 20 && x <= 300 && bool(seq.tempo(1000 * x));
    else if (mm::match(line, "scene", a, 1) && x < slots)
        ok = bool(seq.request({Op::Scene, {0, int(x)}, seq.transport().playing ? When::NextBar : When::Now}));
    else if (mm::match(line, "mute", a, 2) && x >= 1 && x <= tracks && y <= 1) {
        auto mix = seq.mix(x - 1);
        mix.mute = y;
        ok = bool(seq.mix(x - 1, mix));
    } else if (mm::match(line, "mix", a, 3) && x >= 1 && x <= tracks && y <= 48 && z <= 50) {
        auto mix = seq.mix(x - 1);
        mix.transpose = int(y) - 24;
        mix.swing = z;
        ok = bool(seq.mix(x - 1, mix));
    } else if (mm::match(line, "take", a, 1) && x <= tracks) {
        if (!x)
            seq.endTake();
        else
            ok = bool(seq.overdub(x - 1));
    } else if (mm::match(line, "undo", a, 1) && x >= 1 && x <= tracks)
        ok = bool(seq.undo({int(x) - 1, seq.head(x - 1).slot}));
    else if (mm::match(line, "capture", a, 1) && x >= 1 && x <= tracks)
        ok = bool(seq.capture({int(x) - 1, seq.head(x - 1).slot}));
    else if (mm::match(line, "arp", a, 1) && x <= tracks) {
        bool running = seq.transport().playing;
        stop();
        arp = x;
        if (running)
            seq.play();
    } else if (mm::match(line, "wire", a, 2) && x < 10 && y < 32) {
        resetInsert();
        release();
        routes[x] = y;
        ok = wire();
    } else if (mm::match(line, "harmony", a, 1) && x < 2) {
        resetInsert();
        release();
        harmony = x;
        routes[0] = x ? 10 : 1;
        ok = wire();
    } else if (mm::match(line, "minor", a, 1) && x <= 127) {
        minor = x;
        if (harmony)
            route(0, Midi::cc(1, x));
    } else if (!strcmp(line, "normal")) {
        stop();
        harmony = minor = 0;
        std::copy_n(defaults, 10, routes);
        ok = wire();
    } else
        return false;
    return true;
}
void status(uint32_t* info, uint32_t* cables) {
    duet::UsbWindow pump;
    auto t = seq.transport();
    unsigned mute = 0;
    for (unsigned i = 0; i < 8; i++)
        mute |= unsigned(seq.mix(i).mute) << i;
    const unsigned fields[] = {song,
                               unsigned(t.playing),
                               unsigned(t.milliBpm / 1000),
                               unsigned(t.position / step),
                               unsigned(t.recorder + 1),
                               unsigned(seq.rows()),
                               mute,
                               unsigned(seq.head(0).slot),
                               arp,
                               harmony,
                               minor,
                               seq.stats().emitted,
                               seq.stats().overflow,
                               rig.stats().dropped + errors,
                               rig.stats().revision};
    std::copy_n(fields, 15, info);
    std::copy_n(routes, 10, cables);
}
} // namespace band

namespace band {
void replaceChord(dsp::VM* vm) {
    delete chord;
    chord = vm;
    minor = 0;
}
} // namespace band
