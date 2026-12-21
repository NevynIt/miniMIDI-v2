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
  assert(clip.steps[2].key == 70 && clip.steps[2].vel == 89 && peak() > 0);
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
void findNotes() {
  reset();
  p.setPage(Detail);
  pad(0);
  Song original = m.song;
  key(60, 90);
  for (int i : {8, 16, 24, 32})
    assert(p.lamp(i) == 0x9605);
  peak(300); // Still red during the yellow phase of the first step.
  assert(p.lamp(8) == 0x9605);
  key(52, 70);
  assert(p.lamp(16) == 0x9605);
  key(60, 0);
  assert(p.lamp(16) == 0x9905 && p.lamp(8) == 0x9905);
  key(52, 0);
  for (int n = 48; n <= 72; ++n) {
    key(n, 98);
    int role = (n - 36) % 8;
    if (role < 4) {
      constexpr int first[] = {8, 12, 10, 14}, palette[] = {5, 41, 13, 49};
      int mode = n == 60 + role ? 0x9600 : 0x9900;
      assert(p.lamp(first[role]) == (mode | palette[role]));
    }
    key(n, 0);
    peak(1); // Separate the 25 individual trials from the single chord.
  }
  assert(!m.drops);
  for (int n = 48; n <= 72; ++n)
    key(n, 90);
  assert(p.lamp(16) == 0x9605 && p.lamp(12) == 0x9629 && p.lamp(10) == 0x960d &&
         p.lamp(14) == 0x9631);
  int first = p.lamp(8);
  peak(300);
  assert(p.lamp(8) != first);
  for (int n = 72; n >= 48; --n)
    key(n, 0);
  peak(1);
  assert(!m.drops && !p.heldCount);
  assert(!memcmp(&original, &m.song, sizeof original));
  // Old sets keep their original kick. Editing a related sound is independent.
  m.song.clip[0][0].steps[8] = {36, 88};
  key(60, 77);
  assert(p.lamp(16) == 0x9905);
  key(62, 92);
  assert(p.lamp(16) == 0x9905 && p.lamp(10) == 0x960d);
  key(62, 0);
  pad(16);
  assert(p.lamp(16) == 0x9605 && p.hitsAt(16).count == 2 &&
         p.hitsAt(16).notes[1].vel == 77);
  pad(16);
  assert(p.lamp(16) == 0x9905 && p.stepAt(16).key == 36);
  key(60, 0);
  key(36, 94);
  assert(p.lamp(16) == 0x9605);
  p.lost();
  assert(p.lamp(10) == 0x960d);
  // Repeated note-on messages at the top of the valid MIDI range replace
  // the existing hold, even when both aliases of every drum are down.
  for (int n = 0; n < 128; ++n) {
    key(n, 95);
    peak(1);
  }
  key(127, 99);
  assert(p.heldCount == 128 && p.lamp(16) == 0x9605);
  for (int n = 0; n < 128; ++n) {
    key(n, 0);
    peak(1);
  }
  assert(!p.heldCount && !m.drops);
}
void melodicColours() {
  reset();
  tap(98);
  tap(27); // 32 steps, Reed A.
  assert(p.page == Detail && p.t == 2);
  auto original = m.song;
  assert(p.lamp(2) == 0x9615); // Green instrument selector.
  assert(p.lamp(8) == 0x960d && p.lamp(10) == 0x9621);
  assert(!(p.lamp(9) & 127));
  key(62, 92);
  for (int i : {8, 13}) // D4
    assert(p.lamp(i) == 0x960d);
  for (int i : {16, 38}) // D5
    assert(p.lamp(i) == 0x990d);
  assert((panelPacket(16, p.lamp(16)) ==
          std::array<byte, 4>{0x19, 0x99, 0x10, 0x0d}));
  assert(p.lamp(2) == 0x9615 && p.lamp(10) == 0x9121);
  key(74, 84);
  assert(p.lamp(8) == 0x960d && p.lamp(16) == 0x960d);
  key(62, 0);
  assert(p.lamp(8) == 0x990d && p.lamp(16) == 0x960d);
  key(74, 0);
  chord(coord(16));
  assert(peak() > 0 && !memcmp(&original, &m.song, sizeof original));
  p.stop();
  tap(86);
  assert(p.page == Steps && p.lamp(2) == 0x9615);
  key(50, 93);
  assert(p.lamp(2) == 0x990d && p.lamp(1) == 0x9609);
  p.lost();
  assert(p.lamp(2) == 0x9615);
  tap(86);
  // All MIDI pitches, across every melodic instrument, use the same palette.
  constexpr byte hue[] = {5, 9, 13, 17, 21, 33, 37, 41, 45, 49, 53, 57};
  for (int tr = 1; tr < N; ++tr) {
    pad(tr);
    for (int n = 0; n < 128; ++n) {
      m.song.clip[tr][0].steps[0] = {byte(n), 95};
      assert(p.lamp(8) == (0x9600 | hue[n % 12]));
    }
  }
}
void stepBrightness() {
  reset();
  p.setPage(Detail);
  Song original = m.song;
  tap(82);
  assert(p.brightness == Panel::Octave && p.lamp(48) == 0x9001 &&
         p.lamp(49) == 0x9000);
  assert(p.lamp(8) == 0x920d && p.lamp(16) == 0x940d);
  assert(p.lamp(2) == 0x9615 && !(p.lamp(9) & 127));
  key(62, 100);
  assert(p.lamp(8) == 0x960d && p.lamp(16) == 0x990d);
  key(62, 0);
  assert(p.lamp(8) == 0x920d && p.lamp(16) == 0x940d);
  tap(86);
  assert(p.page == Steps && p.lamp(2) == 0x9215);
  tap(83);
  assert(p.beat == 1 && p.brightness == Panel::Octave);
  tap(86);
  chord(83);
  assert(p.mode == 1 && p.brightness == Panel::Octave);
  tap(83);
  assert(p.brightness == Panel::Velocity && p.lamp(49) == 0x9001);
  assert(p.lamp(8) == 0x940d && p.lamp(16) == 0x940d);
  pad(0);
  assert(p.lamp(8) == 0x9605);
  peak(300);
  assert(p.lamp(8) == 0x930d && p.stepAt(8).vel == 55);
  key(60, 99);
  assert(p.lamp(8) == 0x9605 && p.stepAt(8).vel == 115);
  key(60, 0);
  assert(p.lamp(8) == 0x930d && p.stepAt(8).vel == 55);
  p.event(1, 144, coord(8), 127);
  assert(p.lamp(48) == 0x9001 && p.lamp(49) == 0x9001);
  tap(82);
  p.event(1, 128, coord(8), 0);
  assert(p.lamp(48) == 0x9000 && p.lamp(49) == 0x9001);
  assert(p.brightness == Panel::Velocity);
  tap(83);
  assert(p.brightness == Panel::Uniform && p.lamp(49) == 0x9000);
  assert(!memcmp(&original, &m.song, sizeof original));
  pad(2);
  auto &note = m.song.clip[2][0].steps[0];
  tap(82);
  for (int n = 0; n < 128; ++n) {
    note = {byte(n), 100};
    int expected = n < 48   ? 0x90
                   : n < 60 ? 0x91
                   : n < 72 ? 0x92
                   : n < 84 ? 0x94
                            : 0x96;
    assert((p.lamp(8) >> 8) == expected);
  }
  tap(83);
  int previous = 0x90;
  for (int v = 1; v <= 127; ++v) {
    note = {60, byte(v)};
    int lamp = p.lamp(8);
    assert((lamp & 127) == 5 && (lamp >> 8) >= previous &&
           (lamp >> 8) <= previous + 1);
    previous = lamp >> 8;
  }
  assert(previous == 0x96);
  note = {60, 1};
  assert(p.lamp(8) == 0x9005);
  tap(91);
  peak(1);
  assert(p.lamp(8) == 0x9603);
}
void roleDefinition() {
  reset();
  static_assert(sizeof(Snapshot) == 3696);
  static_assert(sizeof(DrumRoles) == 32);
  auto original = m.song;
  DrumRoles other;
  char record[sizeof kitDefinition];
  memcpy(record, kitDefinition, sizeof record);
  assert(other.read(record));
  assert(!other.read("ROLES 0123"));
  record[6 + 28] = '0'; // The tom in tuning 4 takes the kick role.
  record[6 + 63] = '8';
  assert(!other.read(record) && other.role(0, 64) == 4);
  record[6 + 63] = '7';
  assert(other.read(record));
  for (int kit = 0; kit < 8; ++kit)
    for (int n = 0; n < 128; ++n) {
      int id = (drumIndex(n) + kit * 8) % 64;
      assert(other.role(kit, n) == (id == 28 ? 0 : id % 8));
    }
  assert(m.configure(other));
  assert(!memcmp(&original, &m.song, sizeof original));
  p.setPage(Detail);
  pad(0);
  key(64, 90);
  assert(p.lamp(0) == 0x9605 && p.lamp(16) == 0x9905);
  assert(peak() && m.drums[3].voices[4].level && !m.drums[3].voices[0].level);
  pad(9);
  assert(p.stepAt(9).key == 64 && p.lamp(9) == 0x9605);
  key(64, 0);
  p.setPage(Steps);
  assert(p.lamp(8) == 0x9605);
  p.setPage(Play);
  tap(83); // 32 sounds
  assert((p.lamp(36) & 127) == 5);
  pad(3); // The same sound is now on note 40.
  assert((p.lamp(12) & 127) == 5 && (p.lamp(36) & 127) == 21);
  tap(91);
  assert(!m.configure(factoryRoles) && (p.lamp(12) & 127) == 5);
  tap(81);
  m.recording = true;
  assert(!m.configure(factoryRoles));
  m.recording = false;
  assert(m.configure(factoryRoles) && (p.lamp(12) & 127) == 21);
  auto render = [](DrumRoles roles) {
    reset();
    assert(m.configure(roles));
    p.setPage(Detail);
    pad(0);
    key(64, 90);
    tap(91);
    std::array<int16_t, 48000 * 2> samples;
    for (int i = 0; i < 750; ++i) {
      m.render(samples.data() + 128 * i, 64);
    }
    return samples;
  };
  assert(render(factoryRoles) == render(other));
}
void stepListening() {
  reset();
  tap(98); // Shift opens Pages.
  tap(27); // Row 2, pad 4 opens 32 steps.
  tap(32); // Top left selects Kit.
  assert(p.page == Detail && !p.t);
  // Use the firmware's actual USB event packets, including cable and CIN.
  using Packet = std::array<byte, 4>;
  auto packet = [](int i) { return panelPacket(i, p.lamp(i)); };
  Song original = m.song;
  assert((packet(8) == Packet{0x19, 0x96, 0x18, 0x05}));
  peak(300); // 400 ms at 48 kHz
  assert((packet(8) == Packet{0x19, 0x96, 0x18, 0x0d}));
  assert((packet(12) == Packet{0x19, 0x96, 0x1c, 0x29}));
  peak(300);
  assert(p.lamp(8) == 0x9605);
  chord(coord(8));
  assert(peak() > 0 && !ringing(2) && !m.seq.transport().playing);
  assert(m.drums[3].voices[0].level && m.drums[3].voices[2].level);
  assert(!memcmp(&original, &m.song, sizeof original) && p.stepPad < 0);
  p.stop();
  chord(coord(9));
  assert(!peak() && !p.hitsAt(9).count);
  p.event(1, 144, coord(8), 127);
  assert((packet(48) == Packet{0x19, 0x90, 0x52, 0x01}));
  assert((packet(49) == Packet{0x19, 0x90, 0x53, 0x01}));
  assert(p.lamp(48) == 0x9001 && p.lamp(49) == 0x9001 && p.lamp(50) == 0x9000);
  p.event(1, 144, 83, 127);
  assert(p.lamp(8) == 0x960d);
  assert(peak() && !m.drums[3].voices[0].level && m.drums[3].voices[2].level);
  p.event(1, 128, 83, 0);
  p.event(1, 128, coord(8), 0);
  assert(p.hitsAt(8).count == 2 && p.lamp(48) == 0x9000);
  p.event(1, 144, coord(8), 127);
  peak(376);
  p.event(1, 128, coord(8), 0);
  assert(p.hitsAt(8).count == 2);
  key(60, 90);
  assert(p.lamp(8) == 0x9605 && p.lamp(16) == 0x9605);
  assert(p.lamp(12) == 0x9129);
  key(60, 0);
  key(71, 98);
  assert(peak() > 0 && m.drums[4].voices[3].level > 0 && !ringing(2));
  key(71, 0);
  key(39, 67);
  peak(376);
  key(39, 0);
  assert(p.pitches[0] == 71 && !memcmp(&m.song, &original, sizeof original));
  pad(9);
  assert(p.stepAt(9).key == 71 && p.stepAt(9).vel == 96);
  pad(9);
  assert(!p.hitsAt(9).count);
  // Both orders add independent notes. Matching notes remove only themselves.
  p.event(1, 144, coord(8), 127);
  key(71, 60);
  key(71, 0);
  key(42, 101);
  key(42, 0);
  auto hits = p.hitsAt(8);
  assert(hits.count == 4 && hits.notes[0].vel == 115 &&
         hits.notes[2].vel == 60 && hits.notes[3].vel == 101);
  key(40, 85);
  key(40, 0);
  for (int j = 0; j < 4; j++)
    assert(p.lamp(48 + j) == 0x9002);
  assert(p.hitsAt(8).find(40) < 0);
  key(42, 66);
  p.event(1, 128, coord(8), 0);
  key(42, 0);
  assert(p.hitsAt(8).count == 3 && p.hitsAt(8).find(42) < 0);
  key(39, 78);
  pad(16);
  pad(12);
  assert(p.lamp(16) == 0x9631 && p.hitsAt(16).count == 2);
  key(39, 0);
  assert(p.pitches[0] == 71 && p.hitsAt(12).notes[1].vel == 78);
  key(39, 89);
  pad(12);
  key(39, 0);
  assert(p.hitsAt(12).count == 1 && p.stepAt(12).key == 61);
  pad(8);
  assert(!p.hitsAt(8).count && !m.ids[0][0][0]);
  tap(93);
  key(47, 42);
  key(47, 0);
  key(36, 78);
  key(36, 0);
  tap(93);
  assert(p.hitsAt(8).count == 2 && p.hitsAt(8).notes[0].vel == 42 &&
         p.hitsAt(8).notes[1].vel == 78);
  tap(81);
  p.setPage(Files);
  pad(0);
  pad(0);
  pad(39);
  assert(p.files[0].valid());
  auto saved = m.song.drums;
  m.song.drums = {};
  m.song.clip[0][0].steps[0] = {};
  pad(8);
  pad(8);
  assert(!memcmp(&saved, &m.song.drums, sizeof saved));
  assert(m.song.clip[0][0].steps[0].key == 47);
  assert(!memcmp(&m.song.midi, &original.midi, sizeof original.midi));

  reset();
  p.setPage(Steps);
  chord(coord(1));
  assert(p.t == 2 && p.shownPad == 1);
  assert(peak() > 0 && ringing(1) && !ringing(2));
  assert(!memcmp(&original, &m.song, sizeof original));
  p.stop();
  p.event(1, 144, coord(9), 127);
  key(60, 67);
  assert(peak() > 0 && ringing(1) && !ringing(2));
  key(60, 0);
  key(64, 101);
  p.event(1, 128, coord(9), 0);
  key(64, 0);
  auto &step = m.song.clip[1][0].steps[1];
  assert(p.t == 1 && step.key == 64 && step.vel == 101);
  peak(250);
  assert(!ringing(1));
  pad(9);
  assert(!step.vel);
  pad(33);
  key(63, 66);
  key(63, 0);
  assert(!step.vel && p.pitches[p.t] == 63);
  pad(9);
  assert(m.song.clip[1][0].steps[5].key == 63);
  p.event(1, 144, coord(3), 127);
  p.lost();
  p.event(1, 128, coord(3), 0);
  assert(!peak() && p.stepPad < 0 && !p.stepAt(3).vel);
  // An audition of the same pitch must not cut a held key or get recorded.
  reset();
  key(62, 70);
  peak();
  p.setPage(Detail);
  m.recording = true;
  m.armed = 255;
  chord(coord(8));
  assert(peak() > 0 && ringing(2) == 2);
  peak(125);
  assert(ringing(2) == 1 && !memcmp(&m.song, &original, sizeof original));
  key(62, 0);
  peak();
  assert(!ringing(2) && !m.drops);
}
void focusedKeys() {
  reset();
  p.setPage(MIDI);
  pad(17); // Bass has neither a Keys nor a Seq route.
  auto routing = m.song.midi;
  for (auto page : {Device, FX, Detail, Steps}) {
    p.setPage(page);
    p.focus(1);
    key(61, 110);
    assert(peak() > 0 && ringing(1) && !ringing(2));
    p.event(0, 176, 64, 127);
    p.focus(4);
    key(61, 0);
    peak();
    assert(ringing(1) && !ringing(4));
    key(67, 103);
    peak();
    assert(ringing(1) && ringing(4) && !ringing(2));
    p.setPage(Mixer);
    p.event(0, 176, 64, 0);
    key(67, 0);
    peak();
    assert(!ringing(1) && !ringing(4));
    key(64, 111);
    p.setPage(page);
    peak();
    assert(ringing(2) && !ringing(4));
    key(64, 0);
    peak();
    assert(!ringing(2));
    p.lost();
  }
  p.setPage(Play);
  key(36, 90);
  key(36, 0);
  assert(peak() && m.drums[0].voices[0].level && !ringing(2));
  p.setPage(Device);
  p.focus(7);
  tap(93);
  key(52, 103);
  peak();
  assert(ringing(7) && m.song.clip[7][0].steps[0].vel == 103);
  tap(81);
  assert(!memcmp(&routing, &m.song.midi, sizeof routing) && !m.drops);
}

void stackedHits() {
  reset();
  p.setPage(Detail);
  pad(0);
  pad(8);
  for (int d = 0; d < maxHits; ++d) {
    key(36 + d, 87);
    pad(8);
    key(36 + d, 0);
  }
  p.stop();
  tap(91);
  peak();
  for (int d = 0; d < maxHits; ++d)
    assert(m.drums[0].voices[d].level > 0);
  tap(81);
  p.setPage(Edit);
  pad(0);
  pad(8);
  p.setPage(Edit);
  pad(1);
  pad(9);
  pad(9);
  assert(p.hitsAt(9).count == 4);
  p.setPage(Edit);
  pad(2);
  pad(9);
  pad(9);
  assert(!p.hitsAt(9).count);
  p.setPage(Scenes);
  p.setPage(Edit);
  pad(0);
  pad(0);
  p.setPage(Edit);
  pad(1);
  pad(32);
  pad(32);
  for (int d = 0; d < maxHits; ++d)
    assert(m.song.part(0, 4, d).steps[0].key == 36 + d);
  p.setPage(Edit);
  pad(2);
  pad(32);
  pad(32);
  assert(!p.hasNotes(0, 4));
  for (int t = 0; t < N; ++t)
    for (int slot = 0; slot < Rows; ++slot)
      for (int d = 0; d < (t ? 1 : maxHits); ++d)
        for (auto &a : m.song.part(t, slot, d).steps)
          a = {byte(t ? 60 : 36 + d), 96};
  m.rebuild();
  tap(91);
  assert(peak() && !m.drops && !m.seq.stats().overflow);
}
// Compare the actual rendered sound with a one-step pattern through the
// sequencer, including inserts, a dry tap, velocity and the long Pad gate.
unsigned stepRender(int track, bool listen, bool dry) {
  reset();
  memset(m.song.midi.wet, 0, sizeof m.song.midi.wet);
  m.song.midi.wet[2] = 1 << track;
  m.song.midi.source[2] = 2;
  m.song.midi.sink[track] = 4;
  if (dry)
    m.song.midi.tap(2, track);
  for (auto &step : m.song.clip[track][0].steps)
    step = {};
  if (!track)
    m.song.drums = {};
  m.song.clip[track][0].steps[0] = {byte(track ? 62 : 36), 99};
  m.rebuild();
  p.setPage(Detail);
  pad(track);
  if (listen)
    chord(coord(8));
  else
    tap(91);
  unsigned hash = 1;
  for (int i = 0; i < 950; ++i) {
    m.render(pcm, 64);
    for (auto x : pcm)
      hash = hash * 33 + uint16_t(x);
  }
  assert(!m.drops && !ringing(track));
  return hash;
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
  assert(peak() > 0 && ringing(2) == 1 && !ringing(3));
  key(60, 0);
  peak();
  p.setPage(MIDI);
  key(60, 110);
  assert(peak() > 0);
  assert(ringing(2) == 1 && ringing(3) == 3);
  key(60, 0);
  peak();
  assert(!ringing(2) && !ringing(3));
  p.setPage(FX);
  pad(33);
  key(60, 110);
  peak();
  assert(ringing(2) == 3 && !ringing(3));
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
      assert(p.lamp(0) == (h && layout >= 2 ? 0x9908 : 0x9608));
      for (int i = 1; i < 8; ++i)
        assert(p.lamp(i) == 0x9008);
      for (int i = 8; i < 40; i++) {
        auto [d, v, level] = p.hit(i);
        assert(d >= 0 && d < 32 && v > 0 && v < 128);
        constexpr int corners[] = {0x92, 0x96, 0x90, 0x91};
        constexpr int strikes[] = {96, 127, 32, 64};
        int pos = (i / 8 - 1) % 2 * 2 + i % 2;
        if (layout == 1)
          assert(level == 0x94 && v == 100);
        else if (layout == 2) {
          int pair = (1 - h) * 2 + i % 2;
          assert(level == corners[pair] && v == strikes[pair]);
        } else {
          int strength =
              layout == 3 ? (strikes[pos] + 1) / 2 + 64 * h : strikes[pos];
          assert(level == corners[pos] && v == limit(strength));
        }
        int lamp = level * 256 + p.drumColour(36 + d);
        assert(p.lamp(i) == lamp);
        if (!found[d][v])
          ++unique;
        found[d][v] = true;
        p.event(1, 144, coord(i), 127);
        assert(p.lamp(i) == 0x9603);
        p.event(1, 128, coord(i), 0);
        assert(p.lamp(i) == lamp && peak(2) > 0);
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
  static_assert(Snapshot::oldPayload() == 2728);
  auto old = p.files[1];
  old.magic[3] = 1;
  old.song.clip[0][0].steps[0] = {38, 83};
  auto digest = old.digest(Snapshot::oldPayload());
  memcpy(reinterpret_cast<byte *>(&old) + Snapshot::oldPayload(), &digest, 4);
  assert(old.restore() && old.song.clip[0][0].steps[0].key == 38 &&
         old.song.hits(0, 0, 0).count == 1);
  old.magic[3] = 2;
  old.song.part(0, 0, 2).steps[0] = {128, 95};
  old.song.drums.legacy[2] = 56;
  old.hash = old.digest();
  assert(old.restore() && old.song.hits(0, 0, 0).count == 2 &&
         old.song.hits(0, 0, 0).notes[1].key == 56);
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
  findNotes();
  melodicColours();
  stepBrightness();
  roleDefinition();
  stepListening();
  focusedKeys();
  stackedHits();
  for (int tr : {0, 2, 3}) {
    auto sound = stepRender(tr, true, false);
    assert(sound == stepRender(tr, false, false));
    auto dry = stepRender(tr, true, true);
    assert(dry != sound && dry == stepRender(tr, false, true));
  }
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
