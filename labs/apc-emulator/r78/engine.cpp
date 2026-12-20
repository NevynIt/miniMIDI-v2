#include "panel.hpp"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define API extern "C"
#endif

namespace set78 {
Panel panel;
static auto &b = panel.band;
static auto &p = panel;
static auto &e = panel.editor;
static auto &t = session.edit;
f::Screen screen;
char labels[40][16];
uint8_t leds[128][3];
constexpr unsigned colors[] = {36, 56, 28, 12, 8, 44, 32, 52};
constexpr unsigned brightness[] = {145, 147, 149, 150};
void lamp(unsigned n, unsigned value, unsigned status = 144) {
  auto &l = leds[n];
  l[0] = status;
  l[1] = n;
  l[2] = value;
}
template <class... A> void cap(unsigned n, unsigned color, unsigned mode, const char *fmt, A... args) {
  lamp(n, color, mode);
  if constexpr (sizeof...(args))
    std::snprintf(labels[n], sizeof labels[n], fmt, args...);
  else
    std::snprintf(labels[n], sizeof labels[n], "%s", fmt);
}
template <class... A> void line(int row, const char *fmt, A... args) {
  if constexpr (sizeof...(args))
    std::snprintf(screen.lines[row], sizeof screen.lines[row], fmt, args...);
  else
    std::snprintf(screen.lines[row], sizeof screen.lines[row], "%s", fmt);
}
void fileScreen() {
  screen.draw(e, p.dir);
  if (p.previewLoad) {
    line(0, session.dirty ? "DISCARD RAM EDITS?" : "LOAD SET?");
    line(2, "T4 LOAD / STOPPED");
    line(3, "ESC CANCEL");
    screen.paint(-1);
    lamp(67, 2);
  } else if (e.mode == f::Mode::Browse) {
    cap(32, 28, 150, "Save\nas");
    cap(33, 36, 150, "Load");
    cap(39, 12, 149, "Use at\nboot");
    for (unsigned j = 0; j < p.dir.count; ++j)
      cap(j < 8 ? 24 + j : 8 + j, int(j) == e.selected ? 28 : 36, int(j) == e.selected ? 150 : 147,
          "Set %u", j + 1);
    line(3, "SAVE AS / LOAD / ESC");
    screen.paint(-1);
  } else if (e.mode == f::Mode::Edit) {
    for (unsigned n = 0; n < 40; ++n) {
      char c = f::layout[n];
      if (c > ' ') cap(n, c < 'A' ? 36 : 44, 150, "%c", c);
    }
    cap(6, 12, 150, "Space");
    cap(7, 28, 150, "OK");
    cap(15, 8, 150, "DEL");
  } else if (e.confirmKey() >= 0)
    lamp(e.confirmKey(), 2);
  cap(13, 4, 150, "ESC");
}
void draw() {
  auto s = b.owner->read();
  auto tr = s.transport;
  memset(leds, 0, sizeof leds);
  memset(labels, 0, sizeof labels);
  screen = {};
  for (unsigned n = 0; n < 40; ++n)
    lamp(n, 0, 150);
  for (unsigned n = 64; n <= 71; ++n)
    lamp(n, 0);
  lamp(86, p.picker.selecting);
  lamp(91, s.panic ? 2 : unsigned(tr.playing));
  lamp(93, b.recording() ? 1 : b.armed() ? 2 : 0);
  if (p.picker.selecting) {
    for (unsigned i = 0; i < map::pages; ++i)
      if (*names[i])
        cap(map::indexOf(i),
            int(i) == p.picker.candidate ? 3
            : i == p.page()              ? 28
                                         : 36,
            150, "%s", names[i]);
    line(0, "CHOOSE A PAGE");
    line(1, "%s", names[p.picker.candidate < 0 ? int(p.page()) : p.picker.candidate]);
    line(2, "BLUE GO / GREEN STAY");
    line(3, "RELEASE TO CHOOSE");
  } else if (p.page() == Files) {
    fileScreen();
    return;
  } else {
    line(0, "%s / MAIN %u", names[p.page()], t.level);
    line(2, "SPLIT %u / %s", t.split, b.pedal ? "SUSTAIN" : "PEDAL UP");
    if (s.panic)
      line(3, "PANIC / SHIFT PLAY");
    else if (b.armed())
      line(3, "ARM T4 / %s", t.first ? "FIRST NOTE" : "PLAY");
    else if (b.queued >= 0)
      line(3, "NEXT BAR / %s", b.queued ? "BREAK" : "HALO");
    else if (tr.playing)
      line(3, "%s / BAR %u / 125", b.recording() ? "REC T4" : "PLAY",
           unsigned(tr.position / mini::bar) % 8 + 1);
    else
      line(3, "%s / %s", tr.paused ? "PAUSED" : "STOP", t.first ? "FIRST NOTE" : "PLAY");
    switch (p.page()) {
    case Drums:
      line(1, "%s", kits[t.kit]);
      for (unsigned i = 0; i < 8; ++i)
        cap(i + 32, t.kit == i ? 28 : 36, t.kit == i ? 150 : 146, "%s", kits[i]);
      for (unsigned i = 8; i < 40; ++i) {
        auto [voice, v] = map::strike(i);
        auto n = map::indexOf(i);
        cap(n, p.held[n] ? 3 : colors[voice], p.held[n] ? 150 : brightness[(v - 1) / 32], "%s\n%u",
            drums[voice], v);
      }
      break;
    case Voice:
      line(1, "%s / %s", voices[t.low], voices[t.high]);
      for (unsigned i = 0; i < 6; ++i) {
        bool on = (i < 3 ? t.low : t.high) == pcs[i % 3];
        cap(32 + i, i < 3 ? 36 : 12, on ? 150 : 145, "%s\n%s", i < 3 ? "Low" : "High",
            voices[pcs[i % 3]]);
      }
      cap(38, 28, t.ember ? 150 : 145, "Ember");
      cap(39, 28, t.ember ? 145 : 150, "Dry");
      for (int i = 0; i <= 24; ++i)
        cap(map::indexOf(i + 8),
            i + 48 == t.split  ? 3
            : i + 48 < t.split ? 36
                               : 12,
            i + 48 == t.split ? 150 : 147, "%u", 48 + i);
      break;
    case Mixer:
      line(1, "%s", t.ember ? "EMBER" : "DRY");
      for (unsigned i = 0; i < 40; ++i) {
        unsigned row = i / 8;
        cap(map::indexOf(i), colors[row],
            gains[i % 8] <= (row == 4 ? t.level : t.gain[row]) ? 150 : 145, "%s\n%d", levels[row],
            gains[i % 8]);
      }
      break;
    case Patterns:
      line(1, b.song.head(1).slot ? "BREAK" : "FULL BAND");
      line(2, "T4 / %u EVENTS", b.takeRows());
      cap(32, 36, t.first ? 145 : 150, "On\nPlay");
      cap(33, 36, t.first ? 150 : 145, "First\nnote");
      cap(39, 4, 146, "Clear\nT4");
      for (unsigned i = 0; i < 8; ++i)
        cap(16 + i, tr.playing && (tr.position / mini::bar) % 8 == i ? 28 : 44, 148, "Bar %u", i + 1);
      for (int i = 0; i < 2; ++i)
        cap(i, b.queued == i ? 3 : b.song.head(1).slot == i ? 28 : 36, 150, i ? "Break" : "Halo");
      cap(2, 8, 149, "Cancel");
      break;
    }
  }
  for (auto &row : screen.lines)
    for (auto &ch : row)
      if (ch >= 'a' && ch <= 'z') ch -= 32;
  screen.paint(-1);
}

#ifdef R78_HOST
constexpr unsigned batch = 32;
#else
constexpr unsigned batch = 1;
#endif
int16_t pcm[64 * 2 * batch];
int state[64];
} // namespace set78
using namespace set78;
#ifdef R78_HOST
extern "C" uint8_t *image();
extern "C" const char *act(const char *, const char *, unsigned);
static const uint8_t clean[] = {
#include "seed.inc"
};
API uint8_t *card() {
  return image();
}
API int startSet(int fresh) {
  if (fresh) {
    memset(image(), 0, 8 << 20);
    memcpy(image(), clean, sizeof clean);
  }
  auto r = act("start", "", 1);
  if (strcmp(r, "ok") && strcmp(r, "builtIn")) return 0;
  if (!session.source.generation && r65::load("NIGHT 8") != Result::Ok) return 0;
  if (!b.load()) return 0;
  if (fresh) p.commits = p.recalls = p.hits = p.lastVelocity = p.lastVoice = 0;
  p.picker = {};
  p.blur();
  p.say("Loaded %s / v%u", session.source.name, session.source.generation);
  return 1;
}
#else
// The board supplies its mounted R65 volume and its own block driver.
API int mountedSet(uint32_t volume, bool writable) {
  auto r = r65::attach(volume, true, writable);
  if (r == Result::BuiltIn) r = r65::load("NIGHT 8");
  return r == Result::Ok;
}
API int startSet(int) {
  if (!b.load()) return 0;
  p.picker = {};
  p.blur();
  return 1;
}
#endif
API void inputSet(unsigned port, unsigned status, unsigned n, unsigned v, unsigned ms) {
  p.input(port, status, n, v, ms);
}
API void cancelSet(unsigned n) {
  if (n < 128)
    p.abort(n);
  else
    p.blur();
}
API const int16_t *audioSet(unsigned blocks) {
  if (blocks > batch) return nullptr;
  b.peakMeter = 0;
  for (unsigned i = 0; i < blocks; ++i)
    b.block(pcm + i * 128);
  return pcm;
}
API const uint8_t *ledSet() {
  return leds[0];
}
API const uint8_t *oledSet() {
  return screen.bytes[0];
}
API const char *labelSet(int n) {
  if (unsigned(n) < 40) return labels[n];
  if (n >= 40 && n < 44) return screen.lines[n - 40];
  if (n >= 50 && unsigned(n - 50) < session.count) return session.entries[n - 50].name;
  switch (n) {
  case 44:
    return p.message;
  case 45:
    return session.source.name;
  case 46:
    return session.boot.name;
  case 47:
    return kits[t.kit];
  case 48:
    return voices[t.low];
  case 49:
    return voices[t.high];
  default:
    return "";
  }
}
API const int *readSet() {
  draw();
  const auto tr = b.song.transport();
  const auto &s = b.deck.player.stats;
  const auto &m = b.deck.meter;
  int i = 0;
  auto push = [&](auto v) { state[i++] = int(v); };
  push(p.page());
  push(p.picker.selecting);
  push(int(e.mode));
  push(e.selected);
  push(p.previewLoad);
  push(t.split);
  push(t.low);
  push(t.high);
  push(t.kit);
  push(t.ember);
  push(t.first);
  push(t.level);
  for (auto v : t.gain)
    push(v);
  push(b.pedal);
  push(b.deck.down);
  push(tr.playing);
  push(tr.paused);
  push(b.recording());
  push(b.armed());
  push(b.owner->read().panic);
  push(tr.position / 125);
  push(b.song.head(1).slot);
  push(b.queued);
  push(b.launches);
  push(b.launchAt);
  push(b.events);
  push(b.takeRows());
  push(b.deck.voices(0));
  push(b.deck.voices(1));
  push(b.deck.voices(2));
  push(b.deck.voices(3));
  push(m.attacks);
  push(m.combined);
  push(s.steals);
  push(s.clipped + m.clips);
  push(s.starved);
  push(s.missing);
  push(s.dropped);
  push(m.verified);
  push(m.preload);
  push(session.dirty);
  push(session.source.generation);
  push(session.count);
  push(p.commits);
  push(p.recalls);
  push(b.peakMeter);
  push(b.peak);
  push(p.hits);
  push(p.lastVoice);
  push(p.lastVelocity);
  push(b.fallback);
  push(b.song.stats().overflow);
  push(b.deck.selection);
  push(p.picker.shift);
  push(b.frames);
  push(b.broken);
  push(b.song.transport().frame);
  push(b.scoreStart);
  push(std::count(std::begin(b.keysDown), std::end(b.keysDown), true));
  return state;
}
