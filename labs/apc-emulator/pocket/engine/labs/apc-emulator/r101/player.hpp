#pragma once
#include "../performance/panel.hpp"
#include "embedded.hpp"
#ifndef APC_R110
#include "r96/host.hpp"
#endif
#include "r97/speaker.hpp"

// One Panel and Music owner. Core 0 only touches ingress and the panic latch.
namespace r101 {
using r96::Byte;
using r96::Event;
using r96::Origin;
constexpr unsigned block = 48;
constexpr unsigned endFrame = 8 * 96000;

// In the R95 profile even a hardware clamp would drive a pin. No GPIO, PIO
// or DMA calls exist here. Use the same R97 epoch and fold in the digital path.
struct Digital {
  struct Guard {
    ~Guard() {}
  };
  void clamp() {}
  bool takeGap() { return false; }
  void abort() {}
  bool idle() { return true; }
  void reset() {}
  void prime(const uint32_t *) {}
  void send(const uint32_t *) {}
};

template <class Port> struct Ingress {
  r97::Speaker<Port> &sink;
  r97::Buttons buttons[r96::origins]{};
  r96::Ticket observe(const Event &e) {
    auto t = sink.stamp();
    if (e.cable == 1) {
      auto &b = buttons[r96::slot(e.origin)];
      t = b.observe(sink, e.status, e.data1, e.data2);
      if (b.shift || b.stop)
        t.play = false;
    }
    return {t.epoch, t.play};
  }
  void disconnect(Origin o) { buttons[r96::slot(o)] = {}; }
};

template <class Port> struct Player {
  r97::Speaker<Port> &sink;
  live::Panel p;
  mmb1::Bank flash{};
  bool bank = false;
  unsigned owner[4]{}, conflicts = 0, rejected = 0;
  bool showing = false;
  uint32_t cursor = 0, completed = 0;
  explicit Player(r97::Speaker<Port> &s) : sink(s) {}
  void init(const Byte *rom = mmb1::embedded,
            size_t size = sizeof mmb1::embedded) {
    p.init();
    bank = size <= mmb1::flash_limit &&
           mmb1::decode(rom, size, flash) == mmb1::Error::ok;
    p.m.attacks.bind(nullptr, bank ? &flash : nullptr);
  }
  // Adapted from USB Descriptors R96 live.hpp. One writer per logical port.
  // Never claim a sequenced origin when retiring a physical session.
  static unsigned port(const Event &e) {
    #ifdef APC_R110
    constexpr Byte pc[] = {0, 1, 3, 2};
#else
    constexpr Byte pc[] = {3, 1, 0, 2};
#endif
    return e.origin == Origin::Pc      ? pc[e.cable]
           : e.origin == Origin::Guest ? 2
                                       : e.cable;
  }
  static bool belongs(unsigned k, int src) {
    constexpr int route[] = {0, 3, 1, 2};
    return src == route[k] ||
           (!k && src >= live::Music::direct && src < live::Music::direct + live::N) ||
           (k == 1 && src == live::Music::sources);
  }
  void release(unsigned k) {
    auto &m = p.m;
    for (int src = 0; src <= m.sources; ++src)
      if (belongs(k, src))
        m.detachLayer(src, owner[k]);
    int keep = 0;
    for (int i = 0; i < m.queued; ++i) {
      auto &q = m.queue[i];
      bool remove = q.event.cable == 1 && k == 1;
      if (q.event.cable != 1)
        for (int src = 0; src < m.sources; ++src)
          if (q.port == m.from[src] && belongs(k, src))
            remove = true;
      if (!remove)
        m.queue[keep++] = q;
    }
    m.queued = keep;
    if (!k) {
      memset(p.keyOwner, 0, sizeof p.keyOwner);
      p.heldCount = 0;
    } else if (k == 1) {
#ifdef APC_R135
      if (p.page == live::Library) p.m.library.gesture(r135::Key::Cancel);
#endif
      p.shift = p.used = p.armingLine = false;
      p.layerPad = p.confirm = p.action = -1;
      p.clearStep();
      memset(p.pressed, 0, sizeof p.pressed);
      memset(p.audition, 0, sizeof p.audition);
    }
    owner[k] = 0;
  }
  void retire(Origin, uint32_t id) {
    for (unsigned k = 0; k < 4; ++k)
      if (owner[k] == id)
        release(k);
  }
  void rewind() {
#ifdef APC_R105
    // lost() already clears the effects buffers. Do that once per Stop.
    p.m.seq.stop();
#else
    p.stop();
#endif
    p.lost();
  }
  bool service() {
    if (!sink.service())
      return false;
    showing = false;
    rewind();
    memset(owner, 0, sizeof owner);
    p.m.panic = true;
#ifdef APC_R135
    p.m.library.gesture(r135::Key::Panic);
#endif
    p.say("Panic · Play to resume");
    return true;
  }
  void dispatch(const Event &e) {
    const unsigned k = port(e);
    r97::Ticket ticket{e.epoch, e.play};
    bool down = (e.status & 240) == 144 && e.data2;
    bool play = k == 1 && down && e.data1 == 91 && e.play;
    if (!sink.accepts(ticket) || (p.m.panic && !play)) {
      ++rejected;
      return;
    }
    if (showing) {
      if (k == 1 && down && e.data1 == 81)
        finish(false);
      if (k == 1 && (e.status & 240) == 176 && e.data1 == 55)
        p.event(1, e.status, e.data1, e.data2);
      return;
    }
    if (owner[k] && owner[k] != e.session) {
      if (e.origin != Origin::Apc && e.origin != Origin::Guest) {
        ++conflicts;
        return;
      }
      release(k);
    }
    if (!owner[k]) {
      owner[k] = e.session;
      for (int src = 0; src <= p.m.sources; ++src)
        if (belongs(k, src))
          p.m.attackSession[src] = e.session;
    }
    if (k != 1 && (e.status & 240) == 176 && e.data1 == 123) {
      release(k);
      return;
    }
    if (k == 1 && down && e.data1 == 91) {
      if (!play || (!sink.armed() && !sink.arm(ticket)))
        return;
    }
    if (k == 1 && p.shift && down && e.data1 == 93) {
      p.used = true;
      start(e.epoch);
      return;
    }
    p.event(k, e.status, e.data1, e.data2);
    if (p.m.panic)
      sink.panic();
  }
  template <class H> void drain(H &host) {
    service();
    host.drain([this](Origin o, uint32_t id) { retire(o, id); },
               [this](const Event &e) { dispatch(e); }, 64,
               [this] { return p.m.queued < 16; });
    service();
  }
  // Deliberate, local, finite rehearsal. No script can clear Panic. No score
  // clock depends on a PC connection. Only K8, Stop and Panic interrupt it.
  bool start(uint32_t epoch) {
    if (showing || p.m.panic || p.m.seq.transport().playing ||
        !sink.accepts({epoch}))
      return false;
    rewind();
    // The local score has no USB session. A previously attached keyboard
    // can now disappear without retiring the score's own chord or pedal.
    memset(owner, 0, sizeof owner);
    memset(p.m.attackSession, 0, sizeof p.m.attackSession);
    p.m.song.tempo = 120;
    p.m.seq.tempo(120000);
    p.setPage(live::Play);
    p.drumMode = 0;
    p.m.seq.play();
    cursor = 0;
    showing = true;
    return true;
  }
  void finish(bool full) {
    rewind();
    p.setPage(live::MIDI);
    showing = false;
    completed += full;
  }
  void score() {
    if (!showing)
      return;
    if (cursor >= endFrame) {
      finish(true);
      return;
    }
    if (cursor < 96000 && cursor % 24000 == 0) {
      constexpr Byte pad[] = {16, 17, 24, 25};
      Byte n = pad[cursor / 24000];
      p.event(1, 144, n, 127);
      p.event(1, 128, n, 0);
    }
    if (cursor == 96000) {
      p.setPage(live::Device);
      p.focus(2);
      p.event(0, 176, 64, 127);
      for (int n : {62, 65, 69})
        p.event(0, 144, n, 88);
    }
    if (cursor == 144000)
      for (int n : {62, 65, 69})
        p.event(0, 128, n, 0);
    if (cursor == 192000) {
      p.setPage(live::Scenes);
      p.event(0, 176, 64, 0);
    }
    if (cursor == 336000 || cursor == 528000) {
      p.toggleClip(0);
      p.toggleClip(1);
    }
    cursor += block;
  }
  void render(int16_t *stereo) {
    score();
    p.m.render(stereo, block);
  }
};
} // namespace r101
