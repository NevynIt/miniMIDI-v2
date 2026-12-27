#include "mini/sequencer.hpp"
using namespace mini;
static uint32_t events[16384][5];
static unsigned count;
static void emit(void *, const Output &o) {
  if (count < 16384) {
    auto r = events[count++];
    r[0] = o.frame;
    r[1] = o.midi.status;
    r[2] = o.midi.a;
    r[3] = o.midi.b;
    r[4] = o.id;
  }
}
static Sequencer song({nullptr, emit});
extern "C" {
int begin(int bpm) {
  song.reset();
  count = 0;
  return bool(song.tempo(bpm * 1000));
}
int pattern(int slot, int ticks) {
  return bool(song.pattern({0, slot}, {ticks}));
}
int add(int slot, int at, int gate, int status, int a, int b) {
  return bool(song.add({0, slot}, {at, gate, {uint8_t(status), uint8_t(a), uint8_t(b)}}));
}
int run(int slots, int frames, int window) {
  int ids[] = {0, 1, 2, 3, 4, 5, 6, 7};
  if (slots < 1 || slots > 8 || frames <= 0 || frames > 2880000 || window < 1 ||
      !song.chain(0, ids, slots))
    return -1;
  song.play();
  while (frames > 0) {
    int n = frames < window ? frames : window;
    song.advance(n);
    frames -= n;
  }
  song.stop();
  return song.stats().overflow || song.stats().late || count == 16384 ? -1 : int(count);
}
uint32_t *data() {
  return &events[0][0];
}
unsigned bytes() {
  return sizeof(song) + sizeof(events);
}
}
