inline constexpr unsigned count = sizeof hits / sizeof *hits;
inline constexpr unsigned step = 6000, bar = 16 * step, stop = 8 * bar;
static_assert(live::Rows == 5 && live::Length == 32 && live::N == 8);
static_assert(live::maxHits == 4 && live::kitRoot == 60);

// Prepare a spare factory copy before accepting edits. The caller owns it.
// In the exported order, repeated Kit positions are simultaneous layers.
inline void populate(live::Song &s) {
  s.tempo = tempo;
  for (auto &track : s.clip)
    for (auto &clip : track)
      clip = {};
  for (auto &lane : s.drums.extra)
    for (auto &clip : lane)
      clip = {};
  for (int t = 0; t < live::N; ++t)
    s.slot[t] = s.stopped[t] = 0;
  for (auto h : hits) {
    live::Step note{h.key, h.velocity};
    if (h.track) {
      s.clip[h.track][h.scene].steps[h.step] = note;
    } else {
      auto chord = s.hits(0, h.scene, h.step);
      chord.put(note, false);
      s.setHits(h.scene, h.step, chord);
    }
  }
}

enum class Set : Byte { Stock, Afterglow };

// Optional two-set RAM shelf. Use static storage beside the one Panel.
// Copy only the original factory state, before loading a take or any edits.
struct Selector {
  live::Song spare;
  Set active = Set::Stock;
  void init(const live::Panel &p) {
    spare = p.m.song;
    populate(spare);
  }
  bool select(live::Panel &p, Set next) {
    auto &m = p.m;
    auto tr = m.seq.transport();
    if (tr.playing || tr.paused || m.panic || m.recording || m.armed ||
        m.queued || p.shift || p.heldCount || p.stepPad >= 0)
      return false;
    for (auto key : p.keyOwner)
      if (key) return false;
    for (bool pedal : m.pedal)
      if (pedal) return false;
    for (const auto &v : m.voice)
      if (v.held || v.down) return false;
    if (next != active) {
      // No temporary Song on the audio owner's small stack.
      static_assert(std::is_trivially_copyable_v<live::Song>);
      auto a = reinterpret_cast<unsigned char *>(&m.song);
      auto b = reinterpret_cast<unsigned char *>(&spare);
      for (unsigned i = 0; i < sizeof spare; ++i)
        std::swap(a[i], b[i]);
      m.rebuild();
      active = next;
    }
    p.setPage(live::Scenes);
    p.row = p.mode = 0;
    p.bank = 3;
    p.focus(2);
    p.say(active == Set::Stock ? "Stock" : "Afterglow");
    return true;
  }
  // Home bottom left, then its neighbour. Unused on stock R105.
  bool pad(live::Panel &p, int note) {
    if (p.page != live::Home || p.shift || note < 0 || note > 1)
      return false;
    if (!select(p, note ? Set::Afterglow : Set::Stock))
      p.say("Stop, disarm and release keys first");
    return true;
  }
};

// Optional SHOW. Enter only on the owner's existing accepted SHOW path,
// after rewind and before Play. Never call this from an audio interrupt.
inline void prepare(live::Panel &p) {
  p.setPage(live::Scenes);
  p.mode = p.row = 0;
  p.bank = 3;
  for (int t = 0; t < live::N; ++t) {
    p.m.song.slot[t] = p.m.song.stopped[t] = 0;
    p.m.launch(t, 0, true);
  }
  p.focus(2);
}

// The same actions can be played entirely by hand. Feed once before each
// 48-frame block. SHOW owns Play and Stop. All scene changes use NextBar.
template <class Send> inline void cue(unsigned frame, Send send) {
  auto tap = [&](int note) {
    send(1, 144, note, 127);
    send(1, 128, note, 0);
  };
  switch (frame) {
  case 144000: tap(83); break;              // B, keep A Reed
  case 168000: send(0, 144, 62, 88); break; // hold D4 into the next call
  case 180000: send(0, 176, 64, 127); break;
  case 204000: send(0, 128, 62, 0); break;
  case 228000: send(0, 176, 64, 0); break;
  case 312000: tap(84); break;              // C, leave both blank
  case 336000: tap(64); break;              // Clip Stop Kit
  case 342000: tap(65); break;              // Clip Stop Bass
  case 528000: tap(85); break;              // D, return with the band
  }
}
} // namespace r107
