// R100 · 7abeff1 Live panel with R96 sessions and optional R101 sample hooks.
// Adapted from R96 live.hpp and R101 Player. One audio owner, no allocation.
// Copy beside r101/player.hpp. Only R96 can mint or change the current token.
#pragma once
#include "../performance/panel.hpp"
#include "r96/host.hpp"

namespace r100 {
struct Sessions {
  using Origin = r96::Origin;
  uint32_t owner[4]{}; // Keys, panel, guest, PC. One writer per logical input.

  static bool matches(Origin o, uint32_t id) {
    return r96::slot(o) < r96::origins && (id & 15u) == 1 + 2 * r96::slot(o);
  }
  static int port(const r96::Event &e, uint32_t current) {
    if (!matches(e.origin, e.session) || e.session != current)
      return -1;
    constexpr int pc[] = {3, 1, 0, 2};
    if (e.origin == Origin::Pc)
      return e.cable < 4 ? pc[e.cable] : -1;
    if (e.origin == Origin::Guest)
      return e.cable == 0 ? 2 : -1;
    return e.cable < 2 ? e.cable : -1;
  }
  static bool belongs(unsigned k, int src) {
    constexpr int route[] = {0, 3, 1, 2};
    // Direct keys remember the originally focused instrument. Step previews
    // use a separate sentinel even when routed through a sequencer cable.
    return k < 4 && (src == route[k] ||
        (!k && src >= live::Music::direct && src < live::Music::sources) ||
        (k == 1 && src == live::Music::sources));
  }

  void release(live::Panel &p, unsigned k) {
    if (k >= 4 || !owner[k])
      return;
    auto &m = p.m;
#ifdef APC_LIVE_SAMPLES
    for (int src = 0; src <= m.sources; ++src)
      if (belongs(k, src))
        m.detachLayer(src, owner[k]);
#else
    for (auto &v : m.voice)
      if (belongs(k, v.src))
        v = {};
    for (int src = 0; src < m.sources; ++src)
      if (belongs(k, src))
        m.pedal[src] = false;
#endif
    // The host FIFO is already guarded. Also retire the unrendered Live batch
    // before lending this same port to its next session. Preserve FIFO order.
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
      p.placed = false;
    } else if (k == 1) {
      p.shift = p.used = p.armingLine = false;
      p.layerPad = p.confirm = p.action = -1;
      // The panel and the keys can be supplied by different sessions.
      // clearStep() would also forget the other keyboard's held edit pitches.
      p.stepPad = p.shownPad = -1;
      p.fullStep = p.usedKey = false;
      memset(p.pressed, 0, sizeof p.pressed);
      memset(p.audition, 0, sizeof p.audition);
    }
    owner[k] = 0;
  }
  void retire(live::Panel &p, Origin o, uint32_t id) {
    if (matches(o, id))
      for (unsigned k = 0; k < 4; ++k)
        if (owner[k] == id)
          release(p, k);
  }
  bool allowed(unsigned k, const r96::Event &e) const {
    return k < 4 && (!owner[k] || owner[k] == e.session ||
                     e.origin == Origin::Apc || e.origin == Origin::Guest);
  }
  // Call only after port(), epoch, Play and ownership checks all succeed.
  void claim(live::Panel &p, unsigned k, const r96::Event &e) {
    if (owner[k] && owner[k] != e.session)
      release(p, k);
    if (!owner[k]) {
      owner[k] = e.session;
#ifdef APC_LIVE_SAMPLES
      for (int src = 0; src <= p.m.sources; ++src)
        if (belongs(k, src))
          p.m.attackSession[src] = e.session;
#endif
    }
  }
  // Emergency path only, after the R97 ingress clamp. Live owns the sink
  // callback. Silence local state without sending a burst into a closed block.
  void panic(live::Panel &p) {
    p.m.panic = true;
    p.m.seq.attach({});
    p.m.seq.panic();
    p.m.seq.attach({&p.m, live::Music::sequenced});
    p.lost();
    p.placed = p.usedKey = false;
#ifdef APC_LIVE_SAMPLES
    memset(p.m.attackSession, 0, sizeof p.m.attackSession);
#endif
    memset(owner, 0, sizeof owner);
    p.say("Panic · Play to resume");
  }
};
} // namespace r100
