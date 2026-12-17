#include "grooves.hpp"
#include "delta.hpp"
#include <algorithm>
namespace mini::demo {
namespace {
void put(Sequencer &s, Target x, int n, int key, int velocity = 96, int quarters = 3, int repeats = 1) {
  s.add(x, {n * step, step * quarters / 4, Midi::note(key, velocity, x.track, x.track + 1), 100,
            repeats, 1});
}
void drums(Sequencer &s, int slot, const char *pattern, int tr) {
  for (int i = 0; i < 16; ++i) {
    auto c = pattern[i];
    if (c != '.')
      put(s, {tr, slot}, i, pitch[tr],
          c == 'X'   ? 118
          : c == 'x' ? 83
                     : 52,
          c == 'r' ? 4 : 2, c == 'r' ? 3 : 1);
  }
}
void chord(Sequencer &s, Target t, int n, int root, int gate) {
  for (int k : {0, 3, 7, 10})
    put(s, t, n, root + k, 57, gate);
}
} // namespace
void vary(Sequencer &s, Target t, uint32_t seed) {
  if (!s.clear(t)) return;
  auto rand = [&]() {
    seed = seed * 1664525u + 1013904223u;
    return seed >> 16;
  };
  constexpr int scale[] = {0, 3, 5, 7, 10, 12, 15, 17};
  int count = std::min<int>(64, s.pattern(t).length / step);
  for (int i = 0; i < count; i++) {
    auto r = rand() % 100;
    bool on = t.track == 0   ? i % 8 == 0 || r < 13
              : t.track == 1 ? i % 8 == 4 || r < 6
              : t.track == 2 ? r < 70
              : t.track == 6 ? i % 16 == 0
                             : r < 29;
    if (!on) continue;
    if (t.track == 6)
      chord(s, t, i, 48 + (rand() % 2) * 5, 50);
    else {
      // Draw in an explicit order on ARM, WASM and native compilers.
      const int pitchOffset = t.track < 4 ? 0 : scale[rand() % 8];
      const int velocity = 67 + rand() % 50;
      put(s, t, i, pitch[t.track] + pitchOffset, velocity, t.track == 4 ? 6 : 3);
    }
  }
}
void load(Sequencer &s, int song, uint32_t seed) {
  s.reset(seed);
  if (!song) return;
  if (song == 4) {
    s.tempo(100000);
    // The 32 positions in Atlas, sourced from the checked-in performance score.
    constexpr int keys[] = {50, 57, 64, 65, 0, 69, 64, 57, 48, 55, 62, 64, 0,  67, 62, 55,
                            46, 53, 60, 65, 0, 69, 72, 65, 45, 52, 60, 64, 67, 64, 57, 0};
    Pattern p;
    p.length = bar * 2;
    s.pattern({5, 0}, p);
    for (int i = 0; i < 32; i++)
      if (keys[i]) s.add({5, 0}, {i * step, step - 100, Midi::note(keys[i], 96, 0, 1)});
    return;
  }
  if (song == 5) {
    // Orbit. Three beats of bells, seven of bass, four of drums.
    s.tempo(119000);
    constexpr Transform notes[] = {{0, 100, 60}, {7, 74, 45}, {12, 92, 32}, {15, 82, 39}, {19, 60, 48}};
    constexpr Delta bells[] = {{1, 0}, {2, 48}, {4, 48}, {3, 72}, {5, 72}, {0xffff, 48}};
    constexpr Delta bass[] = {{1, 0}, {3, 144}, {2, 144}, {1, 96}, {2, 144}, {0xffff, 144}};
    for (int slot = 0; slot < 3; slot++) {
      int key = slot == 0 ? 38 : slot == 1 ? 43 : 41;
      drums(s, slot, slot == 2 ? "X..x..x.X..x..x." : "X...x...X...x...", 0);
      drums(s, slot, "....X.......X...", 1);
      drums(s, slot, slot == 1 ? "o.X.oxX.o.X.oxXr" : "..X...x...X...x.", 2);
      fromTrigger(s, {5, slot}, Midi::note(key + 24, 94, 5, 6), 96, bells, notes);
      fromTrigger(s, {4, slot}, Midi::note(key, 98, 4, 5), 96, bass, notes);
    }
    Mix m;
    m.echoes = 2;
    m.delay = 3 * step;
    s.mix(5, m);
    return;
  }
  s.tempo(song == 1 ? 112000 : song == 2 ? 94000 : 128000);
  for (int slot = 0; slot < 3; slot++) {
    bool b = slot == 1;
    int root = song == 1 ? 38 : song == 2 ? 33 : 36;
    root += b ? 5 : 0;
    drums(s, slot,
          slot == 2   ? "X...x..x..X.x..."
          : song == 3 ? "X...X...X...X..."
          : song == 2 ? "X..x..X...x..X.."
          : b         ? "X..x..X.X..x.X.."
                      : "X.....x.X..X....",
          0);
    drums(s, slot, slot == 2 ? "....X.....x.X.xr" : b ? "....X..o....X..o" : "....X.......X...", 1);
    drums(s, slot,
          slot == 2   ? "..X...x...X...rr"
          : song == 2 ? "x.X..ox.x..x..X."
                      : "o.X.o.X.oxX.o.Xx",
          2);
    drums(s, slot, b ? ".x...x...x.x...." : "...x....o....X..", 3);
    put(s, {4, slot}, 0, root, 115, 11);
    put(s, {4, slot}, (b ? 4 : 6), root + 7, 89, 6);
    put(s, {4, slot}, 8, root - 2, 105, 6);
    put(s, {4, slot}, 11, root + 3, 93, 9);
    if (slot != 2) put(s, {4, slot}, 15, root + 10, 76, 3);
    constexpr int a[] = {0, 7, 14, 15, 10, 7, 10, 14}, v[] = {12, 10, 7, 3, 10, 7, 3, 5};
    for (int i = 0; i < 8; i++)
      if (i != 2 && i != 5)
        put(s, {5, slot}, 2 * i + (i % 3 == 0), root + 24 + (b ? v[i] : a[i]), i % 3 == 0 ? 88 : 63, 5);
    chord(s, {6, slot}, 0, root + 12, 27);
    chord(s, {6, slot}, 8, root + 10, 29);
    put(s, {7, slot}, 3, root + 34, 69, 6);
    put(s, {7, slot}, 7, root + 31, 62, 3);
    if (slot) put(s, {7, slot}, 12, root + 27, 62, 12);
    if (song == 3 || song == 2)
      for (int tr : {3, 5, 7})
        vary(s, {tr, slot}, seed + tr + 17 * slot);
  }
  for (int tr = 0; tr < tracks; tr++) {
    Mix m;
    m.swing = song == 2 ? 28 : song == 1 ? 10 : 0;
    if (tr == 7) {
      m.echoes = 2;
      m.delay = step * 3;
    }
    s.mix(tr, m);
  }
  Scene fill{{2, 2, 2, keep, keep, keep, keep, halt}};
  s.scene(2, fill);
}
} // namespace mini::demo
