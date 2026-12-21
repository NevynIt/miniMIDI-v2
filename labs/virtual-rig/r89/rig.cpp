#include "rig.hpp"
#include <initializer_list>

namespace views {
namespace {
struct Stroke {
    uint32_t frame;
    uint8_t sender, status, key, velocity;
};
constexpr Stroke score[] = {
#include "score.inc"
};
constexpr const char *names[] = {"Ember", "Glass", "Moss", "Reed", "Orbit", "Nova"};
constexpr const char *inputs[] = {"Keys A", "Keys B", "Chords", "Steps"};
constexpr const char *outputs[] = {"Main L", "Main R", "Print L", "Print R"};
constexpr int shift[] = {0, 12, -12, 7, -5, 19};
constexpr int leftGain[] = {7, 4, 6, 3, 5, 8};
} // namespace

bool Rack::init() {
    // All ports must be registered before Engine::submit. Slot 06 is absent
    // and does not render, accept edits, or enter any bundle until Join.
    auto sourceNode = engine.node();
    for (unsigned i = 0; i < 4; ++i) {
        Id p = sources[i] = engine.port(sourceNode, Side::source, Kind::midi, inputs[i]);
        if (p == none) return false;
        jack[p] = {Sender, Id(i), Id(i / 2), Id(i ^ 1)};
    }
    for (unsigned i = 0; i < players; ++i) {
        auto &s = synth[i];
        s.slot = Id(i);
        s.host = this;
        auto id = engine.node([](void *ctx, Engine &) {
            auto &s = *static_cast<Instrument *>(ctx);
            s.host->render(s);
        }, &s);
        s.input = engine.port(id, Side::sink, Kind::midi, names[i]);
        s.left = engine.port(id, Side::source, Kind::audio, names[i]);
        s.right = engine.port(id, Side::source, Kind::audio, names[i]);
        if (s.right == none) return false;
        jack[s.input] = {InstrumentIn, Id(i), Id(i / 3), none};
        jack[s.left] = {StereoOut, Id(i), Id(i / 3), s.right};
        jack[s.right] = {StereoOut, Id(i), Id(i / 3), s.left};
        for (unsigned group = 0; group < 2; ++group)
            for (unsigned k = 0; k < 2; ++k)
                s.owners[group].route(k, k ? r48::TDM : r48::USB, s.tones[group]);
    }
    auto sinkNode = engine.node();
    for (unsigned i = 0; i < 4; ++i) {
        Id p = sinks[i] = engine.port(sinkNode, Side::sink, Kind::audio, outputs[i]);
        if (p == none) return false;
        jack[p] = {Bus, Id(i), Id(i / 2), Id(p ^ 1)};
    }
    if (engine.ports() != ports) return false;
    auto &w = engine.edit();
    for (auto p : {synth[5].input, synth[5].left, synth[5].right}) w.online(p, false);
    // The pair of PCs can play two distinct C4s on Ember at once.
    constexpr unsigned feed[] = {0, 2, 3, 2, 3};
    for (unsigned i = 0; i < 5; ++i) {
        auto &s = synth[i];
        if (w.set({sources[feed[i]], s.input}, true) != Error::ok ||
            w.set({s.left, sinks[0]}, true) != Error::ok ||
            w.set({s.right, sinks[1]}, true) != Error::ok) return false;
    }
    if (w.set({sources[1], synth[0].input}, true) != Error::ok ||
        w.set({synth[1].left, sinks[2]}, true) != Error::ok) return false;
    wantKey = true;
    prepared = true;
    return engine.submit() == Error::ok;
}

bool Rack::valid(Id from, Id to) const {
    if (!available(from) || !available(to)) return false;
    auto &a = engine.portInfo(from);
    auto &b = engine.portInfo(to);
    return a.side == Side::source && b.side == Side::sink && a.kind == b.kind;
}

// A two-source MIDI fan-in, or a pair of mono audio connections. The two
// audio starting positions on each destination select straight and crossed.
unsigned Rack::pairMask(Id from, Id to) const {
    if (!valid(from, to)) return 4;
    Id other = jack[from].pair;
    if (from >= other) return 4;
    Id target = jack[from].role == Sender ? to : jack[to].pair;
    if (!valid(other, target)) return 4;
    return unsigned(engine.state({from, to}) == State::live) |
           (unsigned(engine.state({other, target}) == State::live) << 1);
}

Error Rack::change(Action action, unsigned f, unsigned t, uint32_t rev) {
    if (prepared) return Error::busy;
    if (rev != engine.stats().revision) return Error::stale;
    if (action < Join || action > Clear || f >= ports || t >= ports) return Error::port;
    Id from = Id(f), to = Id(t);
    if (action == Join) {
        auto &s = synth[5];
        if (available(s.input)) return Error::ok;
        auto &w = engine.edit();
        for (auto p : {s.input, s.left, s.right}) w.online(p, true);
    } else {
        if (!valid(from, to)) return Error::port;
        const bool pair = action == Fill || action == Clear;
        const bool on = action == Connect || action == Fill;
        unsigned mask = pair ? pairMask(from, to) : unsigned(engine.state({from,to}) == State::live);
        if (mask == 4) return Error::port;
        if (mask == (on ? (pair ? 3u : 1u) : 0u)) return Error::ok;
        auto &w = engine.edit();
        auto err = w.set({from, to}, on);
        if (err != Error::ok) return err;
        if (pair) {
            Id target = jack[from].role == Sender ? to : jack[to].pair;
            err = w.set({jack[from].pair, target}, on);
            if (err != Error::ok) return err;
        }
    }
    auto result = engine.submit();
    prepared = result == Error::ok;
    return result;
}

void Rack::render(Instrument &s) {
    if (!available(s.input)) return;
    auto &midi = engine.block(s.input);
    auto *l = engine.block(s.left).pcm, *r = engine.block(s.right).pcm;
    unsigned next = 0;
    for (unsigned frame = 0; frame < engine.frames(); ++frame) {
        while (next < midi.count && midi.events[next].offset == frame) {
            const auto &ev = midi.events[next++];
            const Id src = ev.origin, group = src / 2, member = src % 2;
            auto &owner = s.owners[group];
            auto &p = owner.ports[member];
            auto &tone = s.tones[group];
            // These inputs already passed the single ordered local queue.
            // Serial here is per receiver, not a physical USB packet id.
            auto result = owner.receive({p.generation, ++s.serial[src], member, p.path,
                                         ev.status, ev.a, ev.b}, tone);
            if (result == r48::Attack) {
                ++attacks;
                for (unsigned v = 0; v < r48::Capacity; ++v) {
                    auto &held = owner.voices[v];
                    if (held.velocity && held.source == member && held.key == ev.a &&
                        held.channel == (ev.status & 15))
                        tone.osc[v].step = r48::increments[ev.a + shift[s.slot]];
                }
            } else if (result == r48::Release) ++releases;
            else if (result == r48::Orphan) ++skips;
            else ++drops;
            s.last = uint32_t(engine.stats().frames + frame);
            ++delivered;
            if (receipts < maxReceipts)
                log[receipts++] = {frame, src, s.input, ev.cable, ev.status, ev.a, ev.b, result};
            else ++drops;
        }
        int value = s.tones[0].next() + s.tones[1].next();
        // Keep stereo ports distinct. 6 independent fixed-point instruments
        // feed the real Patchbay summing nodes. No DAC or AudioContext.
        l[frame] = value * leftGain[s.slot] / 48;
        r[frame] = value * (10 - leftGain[s.slot]) / 48;
    }
}

Error Rack::advance(unsigned frames) {
    auto err = engine.begin(frames);
    if (err != Error::ok) return err;
    prepared = false;
    receipts = 0;
    if (!engine.muted() && wantKey != keyDown) {
        keyDown = wantKey;
        if (engine.send(sources[0], {0, Id(keyDown ? 144 : 128), 48, Id(keyDown ? 96 : 0), 0})
            != Error::ok) ++drops;
    }
    // Preserve each fixture's exact sample and order, including mid-block events.
    for (unsigned i = 0; i < frames; ++i) {
        while (cursor < sizeof(score) / sizeof(*score) && score[cursor].frame == phase) {
            auto &n = score[cursor++];
            if (engine.send(sources[n.sender], {Id(i), n.status, n.key, n.velocity, n.sender})
                != Error::ok) ++drops;
        }
        if (++phase == loop) phase = cursor = 0;
    }
    err = engine.run();
    if (err != Error::ok) return err;
    for (Id sink : sinks) {
        auto *pcm = engine.block(sink).pcm;
        for (unsigned i = 0; i < frames; ++i) {
            if (pcm[i] > 32767) { ++clips; pcm[i] = 32767; }
            if (pcm[i] < -32768) { ++clips; pcm[i] = -32768; }
        }
    }
    return Error::ok;
}

void Rack::silence(bool panic) {
    if (panic == engine.muted()) return;
    wantKey = keyDown = false;
    if (panic) engine.panic();
    else engine.resume();
    for (auto &s : synth)
        for (int i = 0; i < 2; ++i) {
            if (panic) s.owners[i].panic(s.tones[i]);
            else s.owners[i].resume();
        }
}

void Rack::report(Report &out) const {
    auto &stats = engine.stats();
    auto &w = engine.active();
    out = {};
    out.frameLo = uint32_t(stats.frames);
    out.frameHi = uint32_t(stats.frames >> 32);
    out.revision = stats.revision;
    out.cables = w.count;
    out.attacks = attacks;
    out.releases = releases;
    out.delivered = delivered;
    out.drops = drops + stats.dropped + stats.stale + stats.overruns;
    out.clips = clips;
    out.muted = engine.muted();
    out.keyDown = keyDown;
    out.receipts = receipts;
    out.skips = skips;
    out.highWater = stats.highWater;
    for (Id p = 0; p < ports; ++p) {
        if (available(p)) out.connected |= 1u << p;
        out.generation[p] = w.generation[p];
    }
    for (unsigned i = 0; i < w.count; ++i) {
        auto &c = w.cables[i];
        if (available(c.from) && available(c.to)) out.routes[c.from] |= 1u << c.to;
    }
    for (auto &s : synth) {
        out.last[s.slot] = s.last;
        if (!available(s.input)) continue;
        ++out.running;
        for (int i = 0; i < 2; ++i)
            for (auto &v : s.owners[i].voices)
                if (v.velocity) out.held[s.slot][2*i+v.source] |= 1u << (v.key - 48);
    }
}
} // namespace views
