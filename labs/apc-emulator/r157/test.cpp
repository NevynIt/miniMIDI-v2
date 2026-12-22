#include "apc.hpp"
#include <cassert>
#include <cstdio>

struct Trace {
  apc::Event last{};
  int count = 0;
  static void push(void *ctx, const apc::Event &e) {
    auto &self = *static_cast<Trace *>(ctx);
    assert(e.frame >= self.last.frame && !(e.status & 15));
    self.last = e;
    ++self.count;
  }
};
struct Fixture {
  Trace trace;
  apc::Surface s;
  apc::Frame &f;
  apc::Feedback out{};
  Fixture(apc::Performance &p, apc::Frame &clock)
      : s(p, 44100, Trace::push, &trace), f(clock) {}
  void key(int n, int v) { assert(s.input(f, 0, v ? 144 : 128, n, v)); }
  void edge(int n, bool down) {
    assert(s.input(f, 1, down ? 144 : 128, n, down ? 127 : 0));
  }
  void tap(int n) {
    edge(n, true);
    edge(n, false);
  }
  void pad(int i) { tap(live::coord(i)); }
  void shift(int n) {
    edge(98, true);
    tap(n);
    edge(98, false);
  }
  void page(int next) {
    tap(98);
    assert(s.panel.page == live::Home);
    pad(next);
    assert(s.panel.page == next);
  }
  void read() {
    assert(s.feedback(f, out));
    for (int i = 0; i < 55; ++i) {
      auto &b = out.lamps[i];
      assert(b[0] == 0x19 && (b[1] & 240) == 144 && b[2] == live::noteAt(i) &&
             b[3] < 128);
    }
  }
};
static const char *admit(void *, apc::Frame, const apc::State &,
                         const apc::State &next) {
  return next.song.strip[2].program == 7 ? "No program memory" : nullptr;
}
static void follow() {
  static apc::Performance p;
  apc::Frame f = 0;
  Fixture a(p, f), b(p, f);
  a.page(live::Steps);
  b.page(live::Detail);
  auto &view = a.s.panel;
  a.tap(6);
  assert(view.visibleBeat() == 6 && view.stepTarget(2).index == 24);
  b.tap(91);
  auto at = [&](int step) {
    f += 480;
    for (auto &cursor : p.cursor)
      cursor.step = step;
    a.read();
    b.read();
    assert(view.t == 2 && view.page == live::Steps &&
           view.visibleBeat() == step / 4);
    assert(a.out.lamps[32 + step / 4][3] == 3);
    assert(b.s.panel.page == live::Detail &&
           b.s.panel.stepTarget(8).index == 0);
    assert(b.out.lamps[8 + step][3] == 3);
  };
  at(3);
  a.edge(10, true); // fourth row, Reed
  at(4);
  assert(a.out.lamps[2][3] == 3 && a.out.lamps[26][3] == 0);
  assert(view.stepTarget(26).index == 7 && view.editTarget(26).index == 3);
  a.key(71, 117);
  a.edge(10, false);
  a.key(71, 0);
  auto &clip = p.song.clip[2][0];
  assert(clip.steps[3].key == 71 && !clip.steps[7].vel);
  at(31);
  a.edge(10, true);
  at(0);
  a.edge(10, false); // short tap belongs to 32 even after wrap
  assert(clip.steps[31].vel == 96 && clip.steps[3].key == 71);
  at(23);
  a.edge(34, true);
  at(2); // jump, first row no longer refers to 21
  a.key(55, 88);
  a.key(55, 0);
  a.edge(34, false);
  assert(clip.steps[20].key == 55 && !clip.steps[0].vel);
  assert(a.trace.last.status == 128 && a.trace.last.path == apc::Path::Focus);
  b.tap(81);
  a.tap(5);
  assert(!p.playing && view.visibleBeat() == 5);
  puts("Steps 4 to 5, 32 to 1, 24 to 3, held assignment, short release, manual "
       "beat and fixed Detail ok");
}
int main() {
  follow();
  using namespace live;
  static apc::Performance p;
  p.apply = admit;
  p.song.midi.wet[0] = 4;
  p.song.midi.wet[4] = 1;
  p.song.audio.wet[0] = 255;
  apc::Frame f = uint64_t(1) << 34;
  Fixture a(p, f), b(p, f);
  assert(!a.s.input(f, 2, 144, 36, 127) && !a.s.input(f, 1, 144, 128, 127));
  assert(!a.s.input(f, 0, 145, 36, 127) && !a.s.input(f, 1, 176, 2, 10));
  assert(!a.s.usb(f, {0x18, 0x90, 98, 127}));
  assert(a.s.usb(f, {0x19, 0x90, 98, 127}));
  assert(a.s.usb(f, {0x18, 0x80, 98, 0}));
  assert(a.s.panel.page == Home);
  a.tap(98);
  apc::Lamps cache;
  a.read();
  int accepted = 0;
  assert(cache.flush(a.out, [&](auto) { return ++accepted < 7; }) == 6);
  auto ok = [](auto packet) { return packet[0] == 0x19; };
  assert(cache.flush(a.out, ok, 3) == 3 && cache.flush(a.out, ok) == 46);
  assert(!cache.flush(a.out, ok));
  cache.reset();
  assert(cache.flush(a.out, ok) == 55);
  for (int i = 0; i <= Detail; ++i)
    a.page(i);
  assert(b.s.panel.page == MIDI);
  a.read();
  assert(a.out.keys[8] == 12 && a.out.keys[2] == 255);
  for (int n = 0; n < 12; ++n)
    assert(a.out.keys[9 + n] == a.s.panel.noteColour(n));
  // One note is held across an edit and a change of focus. Its off is
  // paired with the original direct path, even on a different page.
  a.edge(24, true);
  a.key(62, 95);
  a.edge(24, false);
  assert(a.trace.last.path == apc::Path::Focus && a.trace.last.row == 2);
  assert(p.song.clip[2][0].steps[0].key == 62);
  b.page(Detail);
  b.read();
  assert(b.out.lamps[8][3] == 13);
  a.page(Mixer);
  a.key(62, 0);
  assert(a.trace.last.status == 128 && a.trace.last.wet == 4);
  a.page(Device);
  b.page(Device);
  a.pad(12);
  b.read();
  assert(p.song.strip[2].program == 4 && b.out.lamps[12][1] == 0x96);
  assert(!a.s.input(f, 1, 144, live::coord(15), 127));
  assert(!strcmp(a.s.panel.msg, "No program memory"));
  a.edge(live::coord(15), false);
  b.read();
  assert(p.song.strip[2].program == 4 && b.out.lamps[12][1] == 0x96 &&
         b.out.lamps[15][1] == 0x91);
  b.pad(13);
  a.read();
  assert(a.out.lamps[13][1] == 0x96);
  int tone = p.song.strip[2].tone;
  assert(b.s.input(f, 1, 176, 48, 3));
  assert(p.song.strip[2].tone == tone + 9);
  b.edge(98, true);
  assert(b.s.input(f, 1, 176, 48, 126));
  b.edge(98, false);
  assert(p.song.strip[2].tone == tone + 7 && b.s.panel.page == Device);
  a.page(MIDI);
  b.page(MIDI);
  a.key(64, 100);
  b.pad(2);
  b.pad(1);
  a.read();
  assert(!a.out.keys[2] && a.out.keys[1] == colours[1]);
  assert(a.s.input(f, 0, 144, 64, 0) && a.trace.last.wet == 4 &&
         a.trace.last.b == 0);
  p.song.midi.source[0] = 2;
  a.key(64, 100);
  assert(a.trace.last.wet == 2);
  p.song.midi.source[0] = 0;
  a.key(64, 0);
  assert(a.trace.last.sourceFX() == 2);
  a.page(Device);
  a.key(67, 110);
  assert(a.s.usb(f, {8, 128, 67, 57}) && a.trace.last.b == 57);
  a.key(67, 110);
  assert(a.s.input(f, 0, 144, 67, 0) && a.trace.last.status == 144);
  b.shift(84);
  b.tap(65);
  assert(p.song.strip[1].mute);
  a.shift(84);
  a.read();
  assert(a.out.lamps[41][3] == 1);
  a.page(Play);
  a.read();
  assert(a.out.keys[0] == 255 && a.out.keys[8] == 64);
  int levels[] = {0x90, 0x91, 0x92, 0x96}, notes[] = {16, 17, 24, 25};
  for (int i = 0; i < 4; i++) {
    assert(a.out.lamps[coord(notes[i])][1] == levels[i]);
    a.edge(notes[i], true);
    assert(a.trace.last.a == 36 && a.trace.last.b == limit(32 * (i + 1)));
    a.edge(notes[i], false);
  }
  for (int mode = 0; mode < 4; ++mode) {
    a.tap(82 + mode);
    for (int i = 0; i < 32; ++i)
      a.tap(i);
    assert(a.s.panel.drumMode == mode);
  }
  a.edge(32, true);
  a.edge(16, true);
  assert(a.trace.last.b == 80);
  a.page(Detail);
  a.edge(16, false);
  a.edge(32, false);
  assert(a.trace.last.path == apc::Path::Pads && a.trace.last.status == 128);
  a.pad(0);
  a.tap(83);
  a.edge(24, true);
  a.key(36, 115);
  a.key(38, 33);
  a.edge(24, false);
  a.key(36, 0);
  a.key(38, 0);
  assert(p.song.hits(0, 0, 0).count == 2);
  f += 17640 - f % 17640;
  a.read();
  auto first = a.out.lamps[8];
  f += 17640;
  a.read();
  assert(first[3] != a.out.lamps[8][3] && first[1] != a.out.lamps[8][1]);
  a.shift(24);
  assert(a.trace.last.path == apc::Path::Preview);
  a.edge(25, true);
  f += 22051;
  a.edge(25, false);
  assert(!p.song.hits(0, 0, 1).count);
  a.page(Scenes);
  a.tap(82);
  b.read();
  assert(p.playing && b.out.lamps[53][3] == 1);
  p.song.clip[2][1].steps[0] = {63, 110};
  a.pad(10);
  a.read();
  assert(a.out.lamps[10][1] == 0x9e);
  p.boundary();
  a.read();
  assert(p.song.slot[2] == 1 && a.out.lamps[10][1] == 0x99);
  a.page(Detail);
  a.edge(26, true);
  a.edge(98, true);
  a.key(63, 100); // held while losing the whole device
  assert(a.s.input(f, 0, 176, 64, 127));
  b.key(63, 99);
  int other = b.trace.count;
  assert(a.s.disconnect(f));
  assert(!a.s.panel.shift && !a.s.panel.heldCount);
  assert(a.trace.last.status == 176 && !a.trace.last.b &&
         b.trace.count == other && p.playing);
  assert(!a.s.input(f, 0, 128, 63, 0) && !a.s.feedback(f, a.out));
  assert(a.s.connect(f + 1));
  ++f;
  assert(!a.s.input(f - 1, 0, 144, 60, 90));
  a.edge(26, false);
  assert(!p.song.hits(0, 0, 2).count);
  b.key(63, 0);
  assert(b.trace.last.status == 128);
  // Disconnect must never commit a short tap on a step or a Shift tap.
  a.edge(27, true);
  assert(a.s.disconnect(f));
  assert(a.s.connect(f));
  a.edge(27, false);
  assert(!p.song.hits(0, 0, 3).count);
  a.page(Macros);
  a.pad(8);
  b.page(Macros);
  b.read();
  assert(b.out.lamps[0][3] == 21);
  a.page(Files);
  a.pad(0);
  a.tap(32);
  a.tap(7);
  assert(p.saveVersion == 1 && p.files[0].valid() &&
         !strcmp(p.files[0].name, "A"));
  // Stock R135 library binding, no mounted medium or device.
  struct Cursor {
    r135::Key key{};
    int value = 0;
  } cursor;
  auto &library = a.s.library();
  library.context = &cursor;
  library.gestureFn = [](void *ctx, r135::Key k, int v) {
    *static_cast<Cursor *>(ctx) = {k, v};
  };
  a.tap(98);
  a.pad(12);
  assert(cursor.key == r135::Key::Open);
  a.tap(65);
  assert(cursor.key == r135::Key::Move && cursor.value == 1);
  assert(a.s.input(f, 0, 176, 32, 1) && a.s.input(f, 0, 192, 103, 0));
  assert(cursor.key == r135::Key::Program && cursor.value == 231);
  library.lights = 4 | (2 << 6) | (3 << 12);
  a.read();
  assert(a.out.lamps[2][1] == 0x96 && a.out.lamps[3][3] == 21);
  a.page(Scenes);
  assert(cursor.key == r135::Key::Close);
  b.tap(93);
  assert(p.recording && p.armed);
  p.cursor[1].step = 31;
  p.cursor[1].secondHalf = true;
  b.key(60, 112);
  assert(p.song.clip[1][0].steps[0].vel == 112);
  a.shift(81);
  b.read();
  assert(!p.playing && p.panic && !p.recording && !b.out.lamps[53][3]);
  int count = b.trace.count;
  b.key(60, 0);
  assert(count == b.trace.count);
  b.tap(91);
  assert(!p.panic && p.playing);
  b.tap(81);
  printf("controls ok, events %d/%d, surface %zu, project(8/2) %zu/%zu, "
         "feedback %zu bytes\n",
         a.trace.count, b.trace.count, sizeof(apc::Surface), sizeof(p),
         sizeof(apc::Project<2>), sizeof(a.out));
}
