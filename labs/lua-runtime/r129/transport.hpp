#pragma once
#include <knobs.hpp>
#include "rig.hpp"

namespace rehearsal {
using namespace r129;
inline constexpr unsigned sixteenth = 6000, loop = steps * sixteenth;
inline constexpr unsigned handFrame = 3 * loop + 4 * sixteenth, closeFrame = 4 * loop + 38400,
                          end = 7 * loop;
constexpr Id panel = 3, browser = 47;
enum class Run { Drop, Cancel, NoDraft, Complete, Straight, Dry, Guest };
struct Turn {
  unsigned frame;
  int knob, delta;
};
constexpr Turn turns[] = {
#include "turns.inc"
};
constexpr unsigned turnCount = sizeof turns / sizeof *turns;

struct Band {
  test::Rig rig;
  Knobs knobs;
  Motion &motion = knobs.motion;
  live::Panel &p = rig.p;
  live::Music &m = rig.m;
  live::Strip &reed = m.song.strip[2];
  bool connected = true;
  int edit[3]{14, -9, 24};
  unsigned detachAt = closeFrame;
  unsigned index = 0, captured = 0, writes = 0, commits = 0;
  unsigned last = 0, noteHash = 2166136261u, gates = 0, releases = 0;
  Byte touched = 0;
  bool changed = false;

  Band() {
    rig.choose(true);
    rig.play(test::Free);
  }
  // Browser operations have a separate lease. Validate it before touching
  // the strip. The physical K1/K6 path goes through normal APC ingress.
  bool turn(Id source, int knob, int delta) {
    if (source != panel && !(source == browser && connected && motion.writing(source))) return false;
    if (knob != 1 && knob != 6) return false;
    const int cc = 47 + knob;
    const bool accepted = knobs.turn(p, source, cc, delta, [&]() {
      if (source == panel)
        rig.send(1, 176, cc, delta & 127);
      else
        p.event(1, 176, cc, delta & 127);
    });
    if (accepted && motion.writing(source)) ++captured;
    return accepted;
  }
  void guest(int status, int a, int b) {
    r96::Event e{r96::Origin::Pc,      0, Byte(status), Byte(a), Byte(b), false, 0, browser,
                 rig.frame / 48 * 1000};
    e.epoch = rig.sink.stamp().epoch;
    rig.player.dispatch(e);
  }
  void disconnect() {
    connected = false;
    motion.cancel(browser);
    rig.player.retire(r96::Origin::Pc, browser);
  }
  const live::Voice *held(unsigned source) const {
    for (auto &v : m.voice)
      if (v.src == source && v.key == 62 && v.held) return &v;
    return nullptr;
  }
  void startBlock() {
    changed = knobs.begin(p);
    commits += changed;
    touched = 0;
  }
  void audio() {
    touched = knobs.apply(p);
    writes += (touched & 1) + (touched >> 1);
    last = rig.frame;
    rig.render();
    for (int t = 0; t < live::N; ++t) {
      auto &b = m.patch.block(m.to[t]);
      for (unsigned j = 0; j < b.count; ++j) {
        auto e = b.events[j];
        if (!e.attack() && !e.release()) continue;
        if (t && e.attack()) ++gates;
        if (t && e.release()) ++releases;
        for (unsigned v : {last + e.offset, unsigned(t), unsigned(e.origin), unsigned(e.status),
                           unsigned(e.a), unsigned(e.b)})
          noteHash = (noteHash ^ v) * 16777619u;
      }
    }
  }
  // This is the entire local example. The replay still runs when turn()
  // receives no more traffic. Only the test fixture supplies these events.
  void block(Run run) {
    const unsigned f = rig.frame;
    const bool perform = run != Run::Dry;
    const bool draft =
        run == Run::Drop || run == Run::Cancel || run == Run::Guest || run == Run::Complete;
    if (f == detachAt && connected) {
      if (run == Run::Cancel) motion.cancel(browser);
      if (run == Run::Drop || run == Run::Guest) disconnect();
    }
    startBlock();
    if (!f && perform) motion.learn(panel);
    if (perform && index < turnCount) {
      while (index < turnCount && turns[index].frame == f) {
        auto e = turns[index++];
        turn(panel, e.knob, e.delta);
      }
    }
    if (f == 144000) rig.tap(85); // D on the next bar, with different notes
    if (f == 2 * loop && perform && run != Run::Straight) motion.reverse(true);
    if (f == 3 * loop) motion.reverse(false);
    if (f == handFrame && perform) turn(panel, 1, 1);
    if (f == 4 * loop && draft) motion.learn(browser);
    if (draft && (f == 4 * loop || f == 4 * loop + 18000 || f == 4 * loop + 30000))
      turn(browser, 6, edit[f == 4 * loop ? 0 : f == 4 * loop + 18000 ? 1 : 2]);
    if (f == 4 * loop + 6000) {
      rig.send(0, 144, 62, 84);
      if (run == Run::Guest) guest(144, 62, 83);
    }
    if (f == 4 * loop + 12000) {
      rig.send(0, 176, 64, 127);
      if (run == Run::Guest) guest(176, 64, 127);
    }
    if (f == 4 * loop + 18000) {
      rig.send(0, 128, 62, 0);
      if (run == Run::Guest) guest(128, 62, 0);
    }
    if (f == 4 * loop + 72000) rig.send(0, 176, 64, 0);
    if (f == 6 * loop) motion.recall(1); // explicit local gesture, no browser
    audio();
  }
  void stop(bool panic = false) {
    if (panic)
      rig.shift(81);
    else
      rig.tap(81);
    startBlock();
    audio();
  }
};
} // namespace rehearsal
