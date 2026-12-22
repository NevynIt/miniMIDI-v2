// Compile twice so the unmodified Pocket snapshot and new binding never
// share symbols or headers. Compare each MIDI edge before advancing time.
#include <cstdio>
#ifdef REFERENCE
#include "performance/panel.hpp"
static live::Panel panel;
static void init() { panel.init(); }
static void edge(int cable, int status, int n, int v) {
  panel.event(cable, status, n, v);
  for (int i = 0; i < 55; ++i) {
    auto packet = live::panelPacket(i, panel.lamp(i));
    fwrite(packet.data(), 1, 4, stdout);
  }
  live::byte keys[73];
  panel.keyLights(keys);
  fwrite(keys, 1, 73, stdout);
}
#else
#include "band.hpp"
static Band band;
static void init() {}
static void edge(int cable, int status, int n, int v) {
  band.a.input(0, cable, status, n, v);
  apc::Feedback f;
  band.a.feedback(0, f);
  fwrite(&f, 1, sizeof f, stdout);
}
#endif
static void tap(int n) {
  edge(1, 144, n, 127);
  edge(1, 128, n, 0);
}
static void page(int i) {
  tap(98);
  tap(live::coord(i));
}
static void shifted(int n) {
  edge(1, 144, 98, 127);
  tap(n);
  edge(1, 128, 98, 0);
}
int main() {
  init();
  using namespace live;
  for (int i = 0; i <= Detail; ++i)
    page(i);
  for (int t = 0; t < 8; ++t) {
    tap(32 + t);
    for (int k = 48; k <= 72; ++k) {
      edge(0, 144, k, 96);
      edge(0, 128, k, 0);
    }
    for (int s = 0; s < 32; ++s)
      shifted(coord(8 + s));
    tap(82);
    tap(83);
    tap(83);
  }
  tap(86);
  for (int i = 0; i < 8; ++i)
    tap(i);
  tap(86);
  edge(1, 144, 17, 127);
  edge(0, 144, 72, 86);
  edge(0, 128, 72, 0);
  edge(1, 128, 17, 0);
  page(Play);
  for (int i = 0; i < 4; ++i) {
    tap(82 + i);
    for (int layer = 0; layer <= 1; ++layer) {
      if (layer)
        edge(1, 144, 32, 127);
      for (int j = 0; j < 32; ++j)
        tap(j);
      if (layer)
        edge(1, 128, 32, 0);
    }
  }
  page(Device);
  for (int c = 0; c < 8; ++c) {
    tap(32 + c);
    tap(24 + c);
    for (int k = 0; k < 8; ++k)
      edge(1, 176, 48 + k, k % 2 ? 3 : 125);
  }
  page(Scenes);
  tap(82);
  tap(83);
  for (int i = 0; i < 5; ++i) {
    shifted(82 + i);
    tap(65);
    tap(65);
  }
  tap(93);
  tap(93);
  tap(81);
  page(MIDI);
  tap(35);
  page(Audio);
  tap(35);
  page(Mixer);
  tap(83);
  page(Macros);
  tap(24);
  tap(32);
  page(Files);
  tap(32);
  tap(32);
  tap(7);
}
