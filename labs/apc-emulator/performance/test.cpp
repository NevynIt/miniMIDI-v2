#include "panel.hpp"
#include <cassert>
#include <cmath>
#include <new>
using namespace live;
static Panel p;
static auto &m = p.m;
static int16_t pcm[128];
void tap(int n) {
  p.event(1, 144, n, 127);
  p.event(1, 128, n, 0);
}
void pad(int i) { tap(coord(i)); }
void chord(int n) {
  p.event(1, 144, 98, 127);
  tap(n);
  p.event(1, 128, 98, 0);
}
void key(int n, int v) { p.event(0, v ? 144 : 128, n, v); }
void reset() {
  new (&p) Panel{};
  p.init();
}
int peak(int blocks = 5) {
  int value = 0;
  for (int k = 0; k < blocks; k++) {
    m.render(pcm, 64);
    for (auto x : pcm)
      value = std::max(value, std::abs(int(x)));
  }
  return value;
}
int ringing(int tr) {
  int n = 0;
  for (auto &v : m.voice)
    n += v.tr == tr && v.held;
  return n;
}
void controls() {
  assert(!peak() && !m.drops && m.ids[0][0][0]);
  key(71, 96);
  p.event(0, 176, 64, 127);
  key(71, 0);
  assert(peak() > 0 && ringing(2) == 1);
  auto routes = m.song.midi;
  tap(98);
  assert(p.page == Home);
  pad(3);
  assert(p.page == Scenes);
  chord(84);
  assert(p.mode == 2 && p.page == Scenes);
  tap(66);
  assert(m.song.strip[2].mute);
  tap(66);
  chord(86);
  tap(67);
  assert(p.t == 3);
  chord(70);
  assert(p.bank == 2);
  chord(70);
  assert(p.bank == 4);
  chord(71);
  assert(p.bank == 3);
  for (int i = 0; i < 8; i++) {
    int level = m.song.master;
    p.setPage(i);
    p.turn(7, 1);
    assert(m.song.master == level + 3);
  }
  assert(!memcmp(&routes, &m.song.midi, sizeof routes) && ringing(2) == 1);
  p.event(0, 176, 64, 0);
  peak();
  assert(!ringing(2));
  assert(peak(100) > 0);
  assert(peak(800) > 0);
  assert(!peak());
  p.setPage(Scenes);
  chord(coord(9));
  assert(p.pattern == 1 && p.t == 1);
  tap(91);
  pad(9);
  assert(m.seq.head(1).pending == 1);
  assert(peak(2000) > 0);
  assert(m.seq.transport().position > mini::bar && m.seq.head(1).slot == 1);
  tap(81);
  assert(!peak() && !m.recording);
}
void editing() {
  reset();
  p.setPage(Detail);
  pad(2);
  chord(66);
  assert(p.pattern == 4);
  p.event(1, 144, coord(10), 127);
  key(70, 89);
  p.event(1, 128, coord(10), 0);
  key(70, 0);
  auto &clip = m.song.clip[2][4];
  assert(clip.steps[2].key == 70 && clip.steps[2].vel == 89 && !peak());
  p.setPage(Edit);
  pad(0);
  pad(10);
  p.setPage(Edit);
  pad(1);
  pad(14);
  assert(clip.steps[6].vel == 0);
  pad(14);
  assert(clip.steps[6].key == 70);
  p.setPage(Edit);
  pad(2);
  pad(10);
  tap(98);
  tap(98);
  assert(clip.steps[2].vel == 89);
  p.setPage(Edit);
  pad(2);
  pad(10);
  pad(10);
  assert(!clip.steps[2].vel);
  p.event(1, 144, coord(11), 127);
  p.lost();
  p.event(1, 128, coord(11), 0);
  assert(!clip.steps[3].vel);
  p.setPage(Scenes);
  p.setPage(Edit);
  pad(0);
  tap(82);
  p.setPage(Edit);
  pad(1);
  tap(86);
  tap(86);
  for (int i = 0; i < 8; i++)
    assert(!memcmp(&m.song.clip[i][0], &m.song.clip[i][4], sizeof(Clip)));
  p.setPage(Edit);
  pad(2);
  pad(32);
  pad(32);
  assert(!m.song.clip[0][4].steps[0].vel);
  p.setPage(MIDI);
  p.focus(2);
  tap(93);
  key(64, 103);
  peak();
  key(64, 0);
  tap(93);
  assert(!m.recording && m.song.clip[2][0].steps[0].key == 64 &&
         m.song.clip[2][0].steps[0].vel == 103);
  tap(81);
  chord(81);
  key(60, 90);
  assert(!peak() && m.panic);
  tap(91);
  assert(peak() > 0 && !m.panic);
}
void connections() {
  reset();
  p.setPage(MIDI);
  pad(3);
  chord(coord(2));
  p.setPage(FX);
  pad(17);
  pad(32);
  key(60, 110);
  assert(peak() > 0);
  assert(ringing(2) == 1 && ringing(3) == 3);
  key(60, 0);
  peak();
  assert(!ringing(2) && !ringing(3));
  pad(33);
  key(60, 110);
  peak();
  assert(ringing(2) == 3);
  p.setPage(MIDI);
  pad(2);
  assert(!peak() && !ringing(2));
  p.setPage(Macros);
  pad(10);
  p.setPage(MIDI);
  pad(2);
  p.setPage(Macros);
  pad(2);
  assert(!m.song.midi.connected(0, 2));
  reset();
  p.setPage(Audio);
  pad(2);
  pad(26);
  pad(10);
  p.setPage(Mixer);
  pad(10);
  key(60, 105);
  assert(!peak());
  tap(83);
  assert(peak() > 0);
  p.setPage(FX);
  pad(18);
  assert(m.song.audio.source[2] == 2);
}
void drums() {
  for (int layout = 0; layout < 4; layout++) {
    reset();
    p.setPage(Play);
    tap(82 + layout);
    bool found[32][128]{};
    int unique = 0;
    for (int h = 0; h <= 1; h++) {
      if (h)
        p.event(1, 144, 32, 127);
      for (int i = 8; i < 40; i++) {
        int d, v;
        p.hit(i, d, v);
        assert(d >= 0 && d < 32 && v > 0 && v < 128);
        if (!found[d][v])
          ++unique;
        found[d][v] = true;
        pad(i);
        assert(peak(2) > 0);
      }
      if (h)
        p.event(1, 128, 32, 0);
    }
    assert(unique == (layout < 2 ? 32 : 64));
  }
}
void files() {
  reset();
  p.setPage(Files);
  pad(1);
  pad(0);
  pad(1);
  pad(2);
  pad(39);
  assert(p.files[1].valid() && !strcmp(p.files[1].name, "ABC"));
  pad(1);
  pad(0);
  pad(39);
  assert(p.saveVersion == 1);
  pad(29);
  assert(p.saveVersion == 1);
  m.song.master = 22;
  m.song.clip[0][0].steps[0] = {};
  pad(17);
  pad(17);
  assert(m.song.master == 22 && m.song.clip[0][0].steps[0].vel);
  pad(9);
  pad(9);
  assert(m.song.master == 83 && !m.drops);
  p.files[1].song.slot[0] = 255;
  assert(!p.files[1].valid());
  p.files[1].hash = p.files[1].digest();
  assert(!p.files[1].valid());
}
void lineControl() {
  reset();
  p.setPage(Macros);
  auto toggle = []() { chord(coord(31)); };
  auto confirm = []() { chord(coord(24)); };
  toggle();
  confirm();
  assert(!p.lineOn);
  p.lineAvailable = true;
  confirm();
  assert(!p.lineOn);
  toggle();
  m.frames += 144000;
  confirm();
  assert(!p.lineOn);
  toggle();
  tap(98);
  tap(98);
  confirm();
  assert(!p.lineOn);
  tap(91);
  toggle();
  confirm();
  assert(!p.lineOn);
  tap(81);
  toggle();
  confirm();
  assert(p.lineOn);
  toggle();
  assert(!p.lineOn);
}
void cc() {
  reset();
  p.event(0, 176, 74, 97);
  p.event(0, 192, 6, 0);
  peak();
  assert(m.song.strip[2].tone == 97 && m.song.strip[2].program == 6 &&
         m.song.strip[1].tone == 74);
}
void clipControls() {
  reset();
  p.setPage(Scenes);
  pad(10);
  assert(m.seq.transport().playing && m.seq.head(2).slot == 1);
  peak(30);
  assert(p.lamp(42) == 0x9001);
  tap(66);
  assert(p.lamp(42) == 0x9002 && m.seq.head(2).pending == mini::halt);
  tap(66);
  assert(p.lamp(42) == 0x9001 && m.seq.head(2).pending == mini::none);
  tap(66);
  peak(1650);
  assert(p.lamp(42) == 0x9000 && !m.seq.head(2).enabled);
  assert(m.seq.head(1).enabled);
  tap(66);
  assert(p.lamp(42) == 0x9002 && m.seq.head(2).pending == 1);
  peak(1610);
  assert(p.lamp(42) == 0x9001 && m.seq.head(2).enabled &&
         m.seq.head(2).slot == 1);
  assert(m.seq.head(2).position < mini::step);
  tap(81);
  assert(!m.seq.transport().playing);
  tap(83);
  assert(m.seq.transport().playing && m.seq.head(1).slot == 1 &&
         m.seq.head(2).slot == 1);
  p.setPage(Macros);
  for (int r : {1, 2, 4})
    for (int c = 1; c < 8; c++)
      assert((p.lamp(8 * r + c) & 127) == (p.lamp(8 * r) & 127));
  assert((p.lamp(36) >> 8) == 0x96);
  pad(39);
  assert(m.song.tempo == 136 && (p.lamp(39) >> 8) == 0x96 &&
         (p.lamp(36) >> 8) == 0x91);
  p.setPage(Play);
  for (int c = 0; c < 8; c++)
    assert((p.lamp(c) & 127) == 8);
  p.setPage(Device);
  for (int c = 0; c < 8; c++)
    assert((p.lamp(c) & 127) == colours[c] && (p.lamp(8 + c) & 127) == 49);
}
int main() {
  reset();
  controls();
  editing();
  connections();
  drums();
  files();
  clipControls();
  lineControl();
  cc();
  reset();
  for (int i = 0; i < 55; i++)
    assert(noteAt(i) >= 0 && noteAt(i) < 128);
  for (int page = 0; page <= Name; page++)
    for (int i = 0; i < 55; i++) {
      p.setPage(page);
      int code = p.lamp(i);
      assert((code & 255) <= 127 && (code >> 8) >= 144 && (code >> 8) <= 159);
    }
  p.setPage(Scenes);
  tap(91);
  unsigned hash = 1, clipped = 0;
  long long energy = 0;
  for (int i = 0; i < 7500; i++) {
    if (i == 750)
      tap(83);
    m.render(pcm, 64);
    for (auto x : pcm) {
      hash = hash * 33 + uint16_t(x);
      energy += int(x) * x;
      clipped += std::abs(int(x)) >= 32767;
    }
  }
  assert(energy > 0 && clipped == 0 && !m.drops && !m.seq.stats().overflow);
  printf("10 seconds · hash %08x · rms %.2f · %d clipped · %zu bytes owner · "
         "%zu bytes/set\n",
         hash, sqrt(energy / 960000.), clipped, sizeof(p), sizeof(Snapshot));
}
