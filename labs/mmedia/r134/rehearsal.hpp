#pragma once
#include "audio.hpp"

// Offline clock shared by the host tests and the web lab. Exactly one
// transfer in flight, with deterministic latency even on the last short page.
namespace r134 {
struct Rehearsal {
  Slot &slot;
  Stage stage;
  unsigned latency, key, due = 0, reads = 0, bytes = 0, retries = 0, late = 0;
  bool busy = false;
  uint8_t page[Chunk];
  Rehearsal(Slot &s, unsigned delay, unsigned root)
      : slot(s), latency(delay), key(root) {
    stage.activate(s, s.s.generation);
  }
  void score(unsigned ms) {
    auto title = slot.s.info.title;
    if (!strcmp(title, "Wood") || !strcmp(title, "Switch")) {
      static constexpr uint8_t notes[] = {59, 60, 60, 64, 67, 60,
                                          59, 64, 60, 60, 60, 60};
      static constexpr uint8_t vel[] = {95, 79, 80, 74, 108, 76,
                                        88, 96, 59, 80, 98,  116};
      static constexpr unsigned times[] = {0,    250,  375,  500,  750,  875,
                                           1000, 1250, 1500, 1540, 1580, 1620};
      for (unsigned i = 0; i < 12; ++i) {
        if (times[i] == ms)
          stage.note(notes[i], vel[i]);
        if (times[i] + 32 == ms)
          stage.off(notes[i]);
      }
      if (ms == 1660)
        stage.panic();
      return;
    }
    if (!ms)
      stage.note(key, 99);
    if (!strcmp(title, "Lantern")) {
      if (ms == 68)
        stage.note(key + 4, 110);
      if (ms == 132)
        stage.note(key + 7, 93);
      if (ms == 200)
        stage.sustain(true);
      if (ms == 310) {
        stage.off(key);
        stage.off(key + 4);
        stage.off(key + 7);
      }
      if (ms == 3200)
        stage.sustain(false);
    } else if (ms == 3600)
      stage.off(key);
  }
  void tick(IO io, unsigned ms, int16_t *l, int16_t *r) {
    score(ms);
    auto &p = slot.player;
    for (unsigned guard = 0; guard < R12_PAGES; ++guard) {
      if (!busy && p.request()) {
        busy = true;
        due = ms + latency;
      }
      if (!busy || ms < due)
        break;
      auto q = p.cache.request;
      if (!slot.s.read(io, q, page) ||
          !slot.supply(slot.s.generation, q, page)) {
        ++retries;
        due = ms + std::max(latency, 1u);
        break;
      }
      ++reads;
      bytes += q.size;
      if (ms >= 1000)
        ++late;
      busy = false;
    }
    stage.render48(l, r);
  }
};
} // namespace r134
