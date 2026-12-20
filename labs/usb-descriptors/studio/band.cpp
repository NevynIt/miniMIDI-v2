#include "live.hpp"
#include "mini/sequencer.hpp"
#include "patchbay/engine.hpp"
#include "dsp/vm.hpp"
#include "grooves.hpp"
#include "editor.hpp"
#include "command.hpp"
#include "encoders.hpp"
#include "arrangement.hpp"
#include "project.hpp"
#include "sweep.hpp"

namespace {
using namespace mini;
using namespace studio;
constexpr uint8_t bytes[] = {
#include "HARMONY.DSP.inc"
};
dsp::VM* chord;
patchbay::Engine rig;
bool dirty = true, clearing;
unsigned errors, part, effect = 1;
int nextScene = -1;
void cueEvent(void*, const CueOutput&);
#ifdef STUDIO_TRACE
uint64_t deliveryFrame;
extern "C" void studio_trace(uint64_t frame, int kind, int target, int a, int b, int status);
#endif
void outputEvent(void*, const Output& o) {
#ifdef STUDIO_TRACE
    deliveryFrame = o.frame;
    if (!clearing && o.port != Port::Cue)
        studio_trace(o.frame, -1, o.track, o.midi.a, o.midi.b, o.midi.status);
#endif
    if (!clearing && o.port != Port::Cue)
        emit(o.track + 2, o.midi.status, o.midi.a, o.midi.b);
}
Sequencer seq({nullptr, outputEvent, nullptr, cueEvent});

bool connect() {
    auto& w = rig.edit();
    w.count = 0;
    for (unsigned i = 0; i < 11; i++)
        for (unsigned j = 0; j < 8; j++)
            if ((cfg.routes[i] >> j) & 1)
                if (w.set({uint8_t(i), uint8_t(11 + j)}, true) != patchbay::Error::ok)
                    return false;
    dirty = rig.submit() != patchbay::Error::ok;
    return !dirty;
}
void silence() {
    chord->reset();
    chord->midi(1, cfg.minor);
    band::release();
}
void processor(Midi m) {
    chord->incoming.clear();
    if ((m.status & 240) == 176) {
        chord->midi(m.a, m.b);
        if (m.a == 1)
            cfg.minor = m.b;
    } else
        chord->incoming.append({m.status, m.a, m.b, 3, 1});
    chord->begin(1);
    if (!chord->run() || chord->outgoing.dropped) {
        ++errors;
        silence();
        return;
    }
    for (unsigned i = 0; i < chord->outgoing.count; i++) {
        auto e = chord->outgoing.get(i);
        if (!e.valid(1) || e.status >= 240) {
            ++errors;
            silence();
            return;
        }
        emit(10, e.status, e.data1, e.data2);
    }
}
void panel(unsigned port, unsigned status, unsigned a, unsigned b) {
    auto p = port - 1;
    if ((status >> 4) == 12 && a < 4) {
        cfg.program[p] = a + 1;
        for (auto i : {74, 71, 73, 72})
            cfg.cc[p][i] = 0;
    } else if ((status >> 4) == 11 && a < 120)
        cfg.cc[p][a] = b + 1;
    if (p == 0 && (status >> 4) == 11 && a == 12)
        publish();
    band::output(p, {uint8_t(port), uint8_t(status >> 4), uint8_t(status), uint8_t(a), uint8_t(b)});
}
// R06 publication boundary. Stage the insert and all cables together.
// MIDI consumes one graph edit at the next begin. Audio sees one desk.
void ferryScene(unsigned n) {
    constexpr uint8_t scenes[][9] = {{1, 2, 5, 2, 3, 2, 0, 94, 0},
                                     {2, 1, 6, 1, 3, 1, 0, 110, 0},
                                     {1, 2, 4, 9, 0, 2, 2, 112, 52},
                                     {3, 1, 1, 6, 3, 9, 2, 86, 88}};
    auto& scene = scenes[n];
    part = n;
    wire(2, scene[0]);
    wire(3, scene[1]);
    wire(4, 2);
    wire(5, 4);
    auto& d = cfg.desk;
    for (unsigned i = 2; i <= 6; i++)
        d.audio[i] = scene[i];
    d.buses[0] = effect;
    d.buses[1] = scene[7];
    d.buses[2] = 2;
    d.buses[3] = scene[8];
    publish();
}
void sceneRequest(int value, When when) {
    if (value < 3) {
        if (!seq.request({Op::Scene, {0, value}, when, 0, {}, scorebook::sceneId}))
            ++errors;
        return;
    }
    for (int tr = 0; tr < tracks; tr++) {
        bool rest = value == 3 ? (tr == 1 || tr == 3 || tr == 6 || tr == 7) : (tr < 4 || tr == 7);
        if (!seq.request({rest ? Op::StopTrack : Op::Launch, {tr, 0}, when, 0, {}, scorebook::sceneId}))
            ++errors;
    }
}
void cueEvent(void*, const CueOutput& c) {
    using K = CueKind;
    ++actionCount;
    lastFrame = c.frame;
    lastLane = c.kind == K::Parameter ? c.target : 10 + int(c.kind);
    lastValue = c.value;
#ifdef STUDIO_TRACE
    studio_trace(c.frame, int(c.kind), c.target, c.value, 0, 0);
#endif
    switch (c.kind) {
    case K::Tempo:
        break; // sequencer owns tempo
    case K::Instrument:
        panel(c.target, 192, c.value, 0);
        break;
    case K::Effect:
        effect = c.value;
        break;
    case K::Routes:
        ferryScene(c.value);
        break;
    case K::Parameter:
        switch (c.target) {
        case 1: {
            auto v = sweep::fan(c.value);
            controller(1, 71, sweep::map(v.colour, 0, 10000, 0, 127));
            auto& d = cfg.desk;
            d.strips[2] = (d.strips[2] & ~0x7f00u) | (sweep::map(v.pan, -10000, 10000, 0, 127) << 8);
            // CC12 stores Echo X feedback (Q7, with the usual +1 present bit).
            cfg.cc[0][12] = 1 + sweep::map(v.feedback, 0, 10000, 0, 128);
            publish();
            break;
        }
        case 3:
            nextScene = c.value;
            break;
        case 4:
            controller(1, 1, c.value);
            break;
        case 5:
            cfg.fxKnobs[0] = 128 | (11 + 9 * c.value);
            syncParams();
            bus(1, 1, 26 + 5 * c.value);
            break;
        case 6:
            controller(1, 74, c.value);
            break;
        }
    }
}
void defaults() {
    Setup base{};
    std::copy_n(base.routes, 11, cfg.routes);
    if (cfg.bank)
        for (auto& mask : cfg.routes)
            if (mask & 2)
                mask = (mask & ~2u) | 1;
    cfg.arp = 0;
    dirty = true;
}
uint8_t* pos;
unsigned left;
bool putScore(const void* bytes, unsigned n) {
    if (n > left)
        return false;
    memcpy(pos, bytes, n);
    pos += n;
    left -= n;
    return true;
}
bool getScore(void* bytes, unsigned n) {
    if (n > left)
        return false;
    memcpy(bytes, pos, n);
    pos += n;
    left -= n;
    return true;
}
} // namespace
namespace studio {
void emit(unsigned row, unsigned status, unsigned a, unsigned b) {
    if (row >= 11 || status < 128 || status >= 240 || a >= 128 || b >= 128)
        return;
    if ((dirty && !connect()) || rig.begin(1) != patchbay::Error::ok) {
        ++errors;
        return;
    }
    Midi m{uint8_t(status), uint8_t(a), uint8_t(b), uint8_t(row + 1)};
    rig.send(row, {0, m.status, m.a, m.b, m.source});
    rig.run();
    // Snapshot the destinations before recording, arpeggiation or the MIDI
    // processor can synchronously produce another transaction.
    unsigned mask = 0;
    for (unsigned i = 0; i < 8; i++)
        if (rig.block(11 + i).count)
            mask |= 1u << i;
    for (unsigned i = 0; i < 5; i++)
        if (mask & (1u << i)) {
            if (i == 2 && !m.on())
                continue;
#ifdef STUDIO_TRACE
            if (!clearing && cfg.preset == 5 && (row == 9 || row == 10) && i == 1)
                studio_trace(deliveryFrame, -2, row, m.a, m.b, m.status);
#endif
            band::output(i, {uint8_t(i + 1), uint8_t(status >> 4), m.status, m.a, m.b});
        }
    if (m.on() || m.off()) {
        if (mask & 32)
            seq.input(Input::Record, m);
        if (mask & 128)
            seq.input(Input::Arp, m, cfg.arp ? cfg.arp - 1 : 5);
    }
    if (mask & 64)
        processor(m);
}
void controller(unsigned port, unsigned key, unsigned value) {
    if (key == 1)
        processor(Midi::cc(1, value));
    else
        panel(port, 176, key, value);
}
void wire(unsigned row, unsigned mask) {
    cfg.routes[row] = mask;
    dirty = true;
}
void audio(unsigned row, unsigned mask) {
    cfg.desk.audio[row] = mask;
    publish();
}
void bus(unsigned i, unsigned mode, unsigned level) {
    cfg.desk.buses[2 * i] = mode;
    cfg.desk.buses[2 * i + 1] = level;
    publish();
}
void routeKeys(bool chordRoute) {
    const unsigned dest = cfg.bank ? 1 : 2;
    wire(1, 32 | (chordRoute ? 64 : dest));
    if (cfg.preset == 5)
        wire(9, chordRoute ? 64 : dest);
}
void attachScore(bool automatic) {
    arranged = automatic;
    seq.bind(automatic ? &scorebook::scores[cfg.preset] : nullptr);
    nextScene = -1;
    if (!automatic && seq.pending())
        seq.cancel(scorebook::sceneId);
}
void lead() {
    attachScore(false);
}
bool resetChord() {
    bool ok = band::load(bytes, sizeof bytes, 3);
    return ok;
}
void swapRoutes() {
    lead();
    // Changing voice count keeps the current score, mixer and processing.
    // Redirect B to A on a single-instrument bank. Restore the standard
    // destinations when switching back to the dual rack.
    if (cfg.preset == 1 || cfg.preset == 3)
        cfg.preset = 0;
    defaults();
    if (cfg.bank) {
        cfg.cc[0][74] = 33;
        cfg.cc[0][71] = 33;
        cfg.cc[0][72] = 85;
        cfg.cc[0][7] = 98;
    }
}
void configure() {
    defaults();
    demo::load(seq, cfg.preset == 1 || cfg.preset == 3 ? 0 : cfg.song);
    arranged = false;
    part = 0;
    effect = 1;
    actionCount = lastFrame = lastLane = lastValue = 0;
    if (cfg.bank) {
        cfg.cc[0][74] = 33;
        cfg.cc[0][71] = 33;
        cfg.cc[0][72] = 85;
        cfg.cc[0][7] = 98;
    }
    if (cfg.preset == 1) {
        wire(0, 96);
        wire(2, 64);
        wire(10, 9);
        audio(2, 7);
        bus(0, 1, 39);
    } else if (cfg.preset == 3) {
        ferryScene(0);
    } else if (cfg.preset == 4) {
        wire(6, 1);
        wire(7, 2);
        wire(8, 0);
        wire(9, 0);
        audio(2, 11);
    } else if (cfg.preset == 0) {
        audio(2, 7);
        audio(3, 11);
        bus(0, 1, 35);
        bus(1, 2, 38);
        cfg.desk.strips[2] = 100 | (42 << 8);
        cfg.desk.strips[3] = 90 | (86 << 8);
    }
    if (!scorebook::notes(seq, cfg.preset, recipe.roots))
        ++errors;
    publish();
    syncParams();
    dirty = true;
}
void restorePanel() {
    publish();
    syncParams();
    dirty = true;
    chord->reset();
    chord->midi(1, cfg.minor);
    for (unsigned i = 0; i < 2; i++) {
        if (cfg.program[i])
            band::output(i, {uint8_t(i + 1), 12, 192, uint8_t(cfg.program[i] - 1), 0});
        for (unsigned k = 0; k < 120; k++)
            if (cfg.cc[i][k])
                band::output(i, {uint8_t(i + 1), 11, 176, uint8_t(k), uint8_t(cfg.cc[i][k] - 1)});
    }
}
void begin(unsigned preset, bool automatic) {
    attachScore(automatic);
    if (preset == 2 && automatic && !seq.transport().playing)
        sceneRequest(3, When::Now);
    seq.play();
}
void showStatus(uint32_t* s) {
    auto t = seq.transport();
    s[0] = cfg.preset;
    s[1] = arranged || scripted();
    s[2] = cfg.preset == 3 ? part : unsigned(t.position / bar) % (cfg.preset == 2 ? 16 : 8);
    s[3] = unsigned(t.position / step);
    s[4] = t.playing;
}
bool save(void* buffer, unsigned& length) {
    seq.endTake();
    pos = static_cast<uint8_t*>(buffer);
    left = length;
    if (!saveScore(seq, putScore))
        return false;
    length -= left;
    return true;
}
bool restore(const void* buffer, unsigned length) {
    pos = const_cast<uint8_t*>(static_cast<const uint8_t*>(buffer));
    left = length;
    arranged = false;
    nextScene = -1;
    part = 0;
    effect = 1;
    actionCount = lastFrame = lastLane = lastValue = 0;
    return loadScore(seq, getScore) && !left;
}
} // namespace studio
namespace band {
void replaceChord(dsp::VM* vm) {
    delete chord;
    chord = vm;
    cfg.minor = 0;
}
bool init() {
    if (!resetChord())
        return false;
    auto from = rig.node(), to = rig.node();
    for (unsigned i = 0; i < 19; ++i) {
        bool in = i < 11;
        rig.port(in ? from : to, in ? patchbay::Side::source : patchbay::Side::sink, patchbay::Kind::midi,
                 in ? "Source" : "Destination");
    }
    configure();
    return connect() && !seq.stats().overflow;
}
void input(engine::Midi m) {
    duet::UsbWindow pump;
    if (m.port < 1 || m.port > 2 || m.data1 > 127 || m.data2 > 127 || m.cin != (m.status >> 4))
        return;
    unsigned row = m.port - 1;
    if (m.cin == 8 || m.cin == 9) {
        if (m.cin == 9 && m.data2 && cfg.preset == 1 && arranged) {
            lead();
            seq.stop();
        }
        emit(row, m.status, m.data1, m.data2);
        return;
    }
    if (m.cin == 11) {
        if (m.data1 == 120 || m.data1 == 123) {
            silence();
            return;
        }
        if (!row && m.status == 0xbe && m.data1 >= 48 && m.data1 <= 55) {
            unsigned k = m.data1 - 48, p = k / 4;
            if (!m.data2 || m.data2 == 64)
                return;
            if (k == 3 || k == 7) {
                auto fx = duet::fxState();
                duet::fx(k == 3 ? duet::turn(k, fx & 255, m.data2) : fx & 255,
                         256 | (k == 7 ? duet::turn(k, (fx >> 8) & 127, m.data2) : ((fx >> 8) & 127)));
            } else if (!(k % 4))
                panel(p + 1, 192, duet::turn(k, cfg.program[p] ? cfg.program[p] - 1 : 0, m.data2), 0);
            else {
                bool level = k % 4 == 2;
                unsigned v = (engine::knobsFor(p) >> (level ? 16 : 0)) & 127;
                panel(p + 1, 176, level ? 7 : 74, duet::turn(k, v, m.data2));
            }
            return;
        }
        if (cfg.routes[row] & 64)
            processor(Midi::cc(m.data1, m.data2));
    }
    panel(m.port, m.status, m.data1, m.data2);
}
void advance(unsigned ms) {
    duet::UsbWindow pump;
    // Keep requests out of callbacks. Even during catch-up each window
    // has the same half-open boundary and ordering as R07.
    while (ms--) {
        seq.advance(48);
        if (nextScene >= 0) {
            sceneRequest(nextScene, When::NextBar);
            nextScene = -1;
        }
    }
}
void stop() {
    duet::UsbWindow pump;
    nextScene = -1;
    clearing = true;
    seq.panic();
    clearing = false;
    silence();
}
bool scoreEdit(const char* line, char* reply, unsigned capacity) {
    duet::UsbWindow pump;
    if (!strncmp(line, "score launch ", 13) || !strncmp(line, "score chain ", 12) ||
        !strcmp(line, "score stop") || !strcmp(line, "score one"))
        lead();
    return score::handle(seq, line, reply, capacity);
}
bool command(const char* line, bool& ok) {
    duet::UsbWindow pump;
    unsigned a[4] = {};
    auto& x = a[0];
    auto& y = a[1];
    auto& z = a[2];
    ok = true;
    if (mm::match(line, "audio", a, 2) && x < 7 && y < 16 && !(x == 5 && (y & 4)) && !(x == 6 && (y & 12)))
        audio(x, y);
    else if (mm::match(line, "strip", a, 4) && x < 7 && y <= 127 && z <= 127 && a[3] < 2) {
        cfg.desk.strips[x] = y | (z << 8) | (a[3] << 16);
        publish();
    } else if (mm::match(line, "master", a, 1) && x <= 127) {
        cfg.desk.master = x;
        publish();
    } else if (mm::match(line, "bus", a, 3) && x < 2 && y <= 5 && z <= 127 &&
               (y != 4 || (!x && session.programs[3].size)))
        bus(x, y, z);
    else if (mm::match(line, "param", a, 2) && (x == 74 || x == 71 || x == 7) && y <= 127) {
        cfg.fxKnobs[x == 74 ? 0 : x == 71 ? 1 : 2] = y | 128;
        syncParams();
    } else if (!strcmp(line, "lead"))
        lead();
    else if (mm::match(line, "ferry", a, 1) && x < 4 && cfg.preset == 3)
        lead(), ferryScene(x);
    else if (!strcmp(line, "follow")) {
        if (scripted())
            ok = false;
        else {
            legacyJob = false;
            attachScore(true);
        }
    } else if (!strcmp(line, "start") || !strcmp(line, "sequence")) {
        begin(cfg.preset, arranged);
    } else if (!strcmp(line, "halt"))
        stop();
    else if (mm::match(line, "song", a, 1) && x <= 5) {
        stop();
        lead();
        cfg.song = x;
        cfg.preset = 0;
        demo::load(seq, x);
        ok = !seq.stats().overflow;
    } else if (mm::match(line, "tempo", a, 1))
        ok = x >= 20 && x <= 300 && bool(seq.tempo(1000 * x));
    else if (mm::match(line, "scene", a, 1) && x < slots) {
        lead();
        ok = bool(seq.request({Op::Scene, {0, int(x)}, seq.transport().playing ? When::NextBar : When::Now}));
    } else if (mm::match(line, "mute", a, 2) && x >= 1 && x <= tracks && y <= 1) {
        auto mix = seq.mix(x - 1);
        mix.mute = y;
        ok = bool(seq.mix(x - 1, mix));
    } else if (mm::match(line, "mix", a, 3) && x >= 1 && x <= tracks && y <= 48 && z <= 50) {
        auto mix = seq.mix(x - 1);
        mix.transpose = int(y) - 24;
        mix.swing = z;
        ok = bool(seq.mix(x - 1, mix));
    } else if (mm::match(line, "take", a, 1) && x <= tracks) {
        lead();
        if (!x)
            seq.endTake();
        else
            ok = bool(seq.overdub(x - 1));
    } else if (mm::match(line, "undo", a, 1) && x >= 1 && x <= tracks)
        ok = bool(seq.undo({int(x) - 1, seq.head(x - 1).slot}));
    else if (mm::match(line, "capture", a, 1) && x >= 1 && x <= tracks)
        lead(), ok = bool(seq.capture({int(x) - 1, seq.head(x - 1).slot}));
    else if (mm::match(line, "arp", a, 1) && x <= tracks) {
        bool running = seq.transport().playing;
        stop();
        cfg.arp = x;
        wire(0, x ? 160 : 33);
        if (running)
            begin(cfg.preset, arranged);
    } else if (mm::match(line, "wire", a, 2) && x < 11 && y < 256 && !(x == 10 && (y & 64)) &&
               !(x > 1 && x < 10 && (y & 160))) {
        wire(x, y);
    } else if (mm::match(line, "harmony", a, 1) && x < 2) {
        silence();
        wire(0, x ? 96 : 33);
        wire(10, cfg.bank ? 9 : 10);
    } else if (mm::match(line, "minor", a, 1) && x < 128)
        controller(1, 1, x);
    else if (!strcmp(line, "normal")) {
        stop();
        lead();
        cfg.minor = 0;
        defaults();
        silence();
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
    const unsigned fields[] = {cfg.song,
                               unsigned(t.playing),
                               unsigned(t.milliBpm / 1000),
                               unsigned(t.position / step),
                               unsigned(t.recorder + 1),
                               unsigned(seq.rows()),
                               mute,
                               unsigned(seq.head(0).slot),
                               cfg.arp,
                               unsigned(!!(cfg.routes[0] & 64)),
                               cfg.minor,
                               seq.stats().emitted,
                               seq.stats().overflow,
                               rig.stats().dropped + errors,
                               rig.stats().revision};
    std::copy_n(fields, 15, info);
    std::copy_n(cfg.routes, 11, cables);
}
} // namespace band
namespace studio {
bool control(const char* line) {
    unsigned a[3]{};
    bool ok = false;
    if (band::command(line, ok))
        return ok;
    if (mm::match(line, "program", a, 2) && a[0] >= 1 && a[0] <= 2 && a[1] < 4)
        panel(a[0], 192, a[1], 0);
    else if (mm::match(line, "fx", a, 3) && a[0] < 4 && a[1] < 128 && a[2] < 2)
        duet::fx(a[0], a[1] | a[2] << 8);
    else if ((mm::match(line, "key", a, 3) || mm::match(line, "cc", a, 3)) && a[0] >= 1 && a[0] <= 2 &&
             a[1] < 128 && a[2] < 128)
        duet::send(a[0], line[0] == 'c' ? 176 : a[2] ? 159 : 143, a[1], a[2]);
    else if (!strncmp(line, "score ", 6)) {
        char r[16];
        return band::scoreEdit(line, r, sizeof r) && !strcmp(r, "OK");
    } else
        return false;
    return true;
}
int read(const char* name, unsigned i) {
    if (!strcmp(name, "seq") && i < 15) {
        auto t = seq.transport();
        if (i == 1)
            return t.playing;
        if (i == 2)
            return t.milliBpm / 1000;
        if (i == 3)
            return t.position / step;
        uint32_t s[15], r[11];
        band::status(s, r);
        return s[i];
    }
    if (!strcmp(name, "show") && i < 5) {
        uint32_t s[5];
        showStatus(s);
        return s[i];
    }
    if (!strcmp(name, "routes") && i < 11)
        return cfg.routes[i];
    if (!strcmp(name, "audio") && i < 7)
        return cfg.desk.audio[i];
    if (!strcmp(name, "buses") && i < 4)
        return cfg.desk.buses[i];
    if (!strcmp(name, "strips") && i < 7)
        return cfg.desk.strips[i];
    if (!strcmp(name, "echoFeedback") && !i)
        return echoFeedback();
    if (!strcmp(name, "master") && !i)
        return cfg.desk.master;
    if (!strcmp(name, "script") && !i)
        return scripted();
    if (!strcmp(name, "knobs") && i < 2)
        return engine::knobsFor(i);
    if (!strcmp(name, "peaks") && i < 9)
        return get(peaks[i]);
    if (!strcmp(name, "fxKnobs") && i < 3)
        return cfg.fxKnobs[i] & 127;
    if (!strcmp(name, "images") && i < 4)
        return session.programs[i].size ? band::image(i) : 0;
    if (!strcmp(name, "rack") && i < 3)
        return !i ? cfg.bank : i == 1 ? (cfg.bank ? 6 : 2) : (cfg.bank ? 0 : 3);
    return -1;
}
} // namespace studio
