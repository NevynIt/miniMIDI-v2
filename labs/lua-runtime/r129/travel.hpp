#pragma once
#include "knobs.hpp"
#include "learned.hpp"

namespace r129 {
// Optional example binding on R107 Home. Only active by a deliberate pad.
// No change to Play, Record, K8, the sequencer, the song or file layouts.
struct Travel {
  Knobs k;
  Id pending = 0;
  bool active = false, running = false;
  void init() { k.motion.load(learned); }
  void clear() {
    active = running = false;
    pending = 0;
    k.motion.stop();
  }
  void lost(Id session) {
    if (pending == session) pending = 0;
    k.motion.cancel(session);
  }
  bool button(live::Panel &p, Id session, unsigned n) {
    if (!session || p.page != live::Home || p.shift || n < 2 || n > 5 || p.pressed[n] || p.m.panic)
      return false;
    p.pressed[n] = true;
    p.setPage(live::Scenes);
    p.mode = 0;
    p.bank = 3;
    p.focus(2);
    if (n == 5) {
      clear();
      p.say("Motion off · values held");
    } else if (n == 2) {
      if (!k.motion.owner()) pending = session;
      active = true;
      p.say("Learn K1 and K6 · next two-bar start");
    } else {
      pending = 0;
      k.motion.cancel(k.motion.owner());
      active = true;
      k.motion.reverse(n == 4);
      k.motion.recall();
      p.say(n == 4 ? "Motion reversed" : "Motion forward");
    }
    return true;
  }
  void edge(live::Panel &p) {
    auto t = p.m.seq.transport();
    if (p.m.panic || t.milliBpm != 120000 || (running && !t.playing)) {
      clear();
      return;
    }
    if (!t.playing) return;
    running = true;
    if (k.begin(p)) p.say("Motion captured");
    if (pending && k.motion.learn(pending)) {
      pending = 0;
      k.motion.reverse(false);
      p.say("Learning K1 and K6");
    }
  }
  void turn(live::Panel &p, Id session, int status, int cc, int value) {
    edge(p);
    k.turn(p, session, cc, value < 64 ? value : value - 128, [&] { p.event(1, status, cc, value); });
  }
  template <class Player> void before(Player &player) {
    auto &p = player.p;
    edge(p);
    if (k.apply(p)) {
      if constexpr (requires { player.musicalEdits; }) ++player.musicalEdits;
    }
  }
};
} // namespace r129
