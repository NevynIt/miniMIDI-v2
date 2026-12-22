// Memory-only USB, lamps and stalled audio consumer. All production logic
// comes from the same Panel, Sequencer, Patchbay, R96, R97 and optional R99.
#pragma once
#include "../checked/player.hpp"
#include <cassert>
#include <new>
namespace trial {
using namespace r96;
using u32 = uint32_t;
using Stereo = int16_t[96];
constexpr Origin A = Origin::Apc, G = Origin::Guest, P = Origin::Pc;
constexpr unsigned flag(Origin o) { return 1u << slot(o); }
constexpr int keySource(Origin o) { return o == A ? 14 : o == G ? 1 : 2; }
constexpr bool any(const Stereo &block) {
    for (auto v : block)
        if (v)
            return true;
    return false;
}
struct MemoryBus {
    bool device() { return true; }
    bool pio() { return true; }
    Packet lights[128]{};
    unsigned writes = 0, stall = 0;
    bool write(unsigned address, Packet p) {
        if (stall) {
            --stall;
            return false;
        }
        if (address || p[0] != 0x19 || p[2] >= 128)
            return false;
        lights[p[2]] = p;
        ++writes;
        return true;
    }
    void flush(unsigned) {}
    void serviceDevice() {}
    void serviceHost() {}
};
struct Consumer {
    struct Guard { ~Guard() {} };
    const u32 *bank = nullptr;
    bool blocked = false, muted = true;
    unsigned clamps = 0, aborts = 0, primes = 0, resets = 0, cursor = 0;
    void clamp() { muted = true; ++clamps; }
    void abort() { ++aborts; }
    bool idle() { return !blocked; }
    bool takeGap() { return false; }
    void reset() { assert(!blocked); bank = nullptr; ++resets; }
    void prime(const u32 *p) {
        assert(!blocked);
        for (unsigned j = 0; j < 48; ++j)
            assert(p[j] == 0);
        ++primes;
        muted = false;
        send(p);
    }
    void send(const u32 *p) { bank = p; cursor = 0; }
    u32 output() const { return (muted || !bank) ? 0 : bank[cursor]; }
};

struct Rig;
inline Rig *active;
struct Rig {
    MemoryBus bus;
    Host<MemoryBus> host{bus};
    Consumer port;
    r97::Speaker<Consumer> sink{port};
    r101::Ingress<Consumer> ingress{sink};
    r101::Player<Consumer> x{sink};
    live::Panel &p = x.p;
    live::Music &m = p.m;
    Lamps paint;
    Stereo pcm{};
    u32 block = 0;
    void init(bool unison = false) {
        active = this;
        host.observe = [](const Event &e) { return active->ingress.observe(e); };
        host.disconnected = [](Origin o) { active->ingress.disconnect(o); };
        bool native = host.begin(true);
        assert(native && host.hosting());
        (void)native;
        x.init();
        // Install factory routes in the silent pre-roll. Stamp frame 0 on Play.
        x.render(pcm);
        m.song.tempo = 120;
        m.seq.tempo(120000);
        if (unison) {
            m.song.midi.wet[1] = m.song.midi.wet[3] = 4;
            m.wire();
            x.render(pcm);
        }
        for (Origin o : {A, G, P})
            mount(o);
    }
    u32 mount(Origin o) {
        return o == A ? host.mount(0, 0x09e8, 0x004e, 2, 2)
             : o == G ? host.mount(1, 0xface, 0x0123, 1, 0)
             : o == P ? host.pc()
             : o == Origin::Sim ? host.mount(2, 0xf00d, 0x0096, 2, 2)
             : host.replay();
    }
    static Packet packet(unsigned cable, unsigned status, unsigned n, unsigned v) {
        return {Byte(cable << 4 | (status >> 4)), Byte(status), Byte(n), Byte(v)};
    }
    bool offer(u32 id, unsigned cable, unsigned status, unsigned n, unsigned v) {
        active = this;
        return host.receive(id, packet(cable, status, n, v), 0xffffe000u + block * 1000u);
    }
    void midi(Origin o, unsigned cable, unsigned status, unsigned n, unsigned v = 0) {
        bool ok = offer(host.session(o), cable, status, n, v);
        assert(ok);
        (void)ok;
    }
    void key(Origin o, int n, int v) { midi(o, 0, v ? 144 : 128, n, v); }
    void pedal(Origin o, bool down) { midi(o, 0, 176, 64, down ? 127 : 0); }
    void press(int n, bool down) { midi(A, 1, down ? 144 : 128, n, down ? 127 : 0); }
    void tap(int n) { press(n, true); press(n, false); }
    void page(int id) { tap(98); tap(live::coord(id)); }
    void detach(Origin o) {
        active = this;
        bool ok = host.detach(host.session(o));
        assert(ok);
        (void)ok;
    }
    void lampsOnce() {
        paint.paint(host, A, [this](unsigned i) { return light(i); });
        host.poll();
    }
    Packet light(unsigned i) const { return live::panelPacket(i, p.lamp(i)); }
    void drain() { active = this; x.drain(host); }
    void render() {
        x.render(pcm);
        ++block;
    }
    void run() { drain(); render(); }
    int gates(int src, int key = -1, bool physical = false) const {
        int n = 0;
        for (auto &v : m.voice)
            n += v.src == src && (key < 0 || v.key == key) && (physical ? v.down : v.held);
        return n;
    }
    int samples(int src, u32 session) const {
        int n = 0;
#ifdef APC_LIVE_SAMPLES
        for (unsigned j = 0; j < m.attacks.capacity; ++j) {
            const auto &v = m.attacks.voice(j);
            n += v.sample && v.source == src && v.session == session;
        }
#else
        (void)src;
        (void)session;
#endif
        return n;
    }
    bool quiet() const {
        if (any(pcm) || p.shift || m.soundingDrums || p.heldCount || m.queued || m.recording ||
            m.seq.pending() || m.seq.scheduled() || m.seq.voices() || m.seq.transport().playing)
            return false;
        for (auto &v : m.voice)
            if (v.held || v.down || v.level)
                return false;
        for (auto owner : x.owner)
            if (owner)
                return false;
        for (auto owner : p.keyOwner)
            if (owner)
                return false;
        for (auto on : p.pressed)
            if (on)
                return false;
        for (auto n : p.audition)
            if (n)
                return false;
        for (auto down : m.pedal)
            if (down)
                return false;
        for (const auto &line : m.delay)
            for (auto value : line)
                if (value)
                    return false;
#ifdef APC_LIVE_SAMPLES
        if (m.attacks.active())
            return false;
#endif
        return true;
    }
};
} // namespace trial
