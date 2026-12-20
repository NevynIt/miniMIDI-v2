// Generate the R46 source score and the ordered output of the real R04 reader.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "r04/project.hpp"
#include <cassert>
#include <cstdio>
#include <vector>

using namespace mini;
static FILE *file;
static bool writeBytes(const void *p, unsigned n) { return fwrite(p, 1, n, file) == n; }
static bool readBytes(void *p, unsigned n) { return fread(p, 1, n, file) == n; }

static void compose() {
  Sequencer s;
  CueTrack cues;
  assert(cues.span(8 * bar, false));
  assert(cues.add({0, CueKind::Tempo, 0, 125000}));
  s.bind(&cues);
  assert(s.tempo(125000));
  for (int track = 0; track < 3; ++track)
    assert(s.pattern({track, 0}, {8 * bar, false}));

  // One shared sampler. Select a program before each group of simultaneous attacks.
  const int channels[] = {0, 1, 9};
  int last[] = {-1, -1, -1};
  auto hit = [&](int track, int at, int gate, int key, int velocity) {
    const int ch = channels[track];
    if (at != last[track]) {
      Midi pc{uint8_t(192 + ch), uint8_t(track)};
      assert(s.add({track, 0}, {at * step, 0, pc}));
      last[track] = at;
    }
    assert(s.add({track, 0}, {at * step, gate * step, Midi::note(key, velocity, ch)}));
  };
  // D minor, B flat, F, C. The high voice answers the keys in the second half.
  const int keys[][3] = {{50, 53, 57}, {50, 53, 58}, {53, 57, 60}, {52, 55, 60}};
  const int bells[][4] = {{69, 72, 76, 74}, {65, 69, 72, 70}, {69, 72, 77, 76}, {67, 71, 74, 72},
                          {74, 77, 76, 69}, {70, 72, 77, 74}, {72, 76, 77, 81}, {76, 72, 69, 74}};
  for (int b = 0; b < 8; ++b) {
    int t = b * 16;
    for (int key : keys[b % 4])
      hit(0, t + (b ? 0 : 2), 5, key, 74);
    hit(0, t + 8, 4, keys[b % 4][0], 83);
    for (int j = 0; j < 4; ++j)
      hit(1, t + 3 + j * 3, 2, bells[b][j], j == 2 ? 99 : 81);
    if (b)
      hit(2, t, 2, 36, 112);
    hit(2, t + 3, 1, 42, 48);
    hit(2, t + 4, 2, 38, 96);
    hit(2, t + 6, 2, b % 2 ? 46 : 42, 68);
    hit(2, t + 8, 2, 36, 96);
    hit(2, t + 10, 1, 42, 52);
    hit(2, t + 12, 2, b % 2 ? 39 : 38, 88);
    if (b == 3) {
      hit(2, t + 13, 1, 45, 80);
      hit(2, t + 14, 1, 41, 90);
    } else if (b == 7)
      hit(2, t + 13, 1, 49, 66);
  }
  file = fopen("song.sqc", "wb");
  assert(file && score::save(s, writeBytes) && fclose(file) == 0);
}

int main() {
  compose();
  Sequencer song;
  CueTrack controls;
  file = fopen("song.sqc", "rb");
  assert(file && score::load(song, controls, readBytes));
  assert(fgetc(file) == EOF && fclose(file) == 0);
  assert(!song.transport().playing && song.transport().milliBpm == 125000);
  std::vector<Output> log;
  song.attach({&log, [](void *ctx, const Output &o) {
                 static_cast<std::vector<Output> *>(ctx)->push_back(o);
               }});
  song.play();
  song.advance(8 * 4 * hz * 60 / 125);
  assert(!log.empty() && log.front().frame == 11520);
  // Array order is the sequencer's callback order even on a shared frame.
  puts("[");
  for (const auto &o : log)
    printf("  [%llu,%u,%u,%u,%u]%s\n", (unsigned long long)o.frame, o.track, o.midi.status,
           o.midi.a, o.midi.b, &o == &log.back() ? "" : ",");
  puts("]");
}
