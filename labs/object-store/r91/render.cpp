// Fixed16 rehearsal only. No output device. Both synths consume the same
// sequencer callback; only destination channels and program numbers change.
#include "ff.h"
#include "r04/project.hpp"
#include "r76/deck.hpp"
#include "restore.hpp"
#include <cstring>

namespace restore {
#include "fixtures.hpp"
constexpr unsigned length = 737280;
static unsigned pos, frame, events, peak;
static bool bad;
static mini::Sequencer song;
static mini::CueTrack cues;

#ifdef R91_HOST
static int16_t raw[length], finalMix[length];
static unsigned delivered[360][5];
extern "C" const void *trace(unsigned which) {
  if (which == 0)
    return raw;
  if (which == 1)
    return finalMix;
  return delivered;
}
#endif
static bool read(void *p, unsigned n) {
  if (n > playing.length - pos)
    return false;
  memcpy(p, playing.bytes + pos, n);
  pos += n;
  return true;
}
static void deliver(void *ctx, const mini::Output &o) {
  if (o.track >= 3 || o.frame != frame || events >= 360) {
    bad = true;
    return;
  }
  auto m = o.midi;
  const auto *x = r65::session.edit.extension;
  m.status = (m.status & 240) | route(o.track);
  if ((m.status >> 4) == 12 && x[Instrument])
    m.a = r76::Soft;
#ifdef R91_HOST
  auto *p = delivered[events];
  p[0] = frame;
  p[1] = o.track;
  p[2] = m.status;
  p[3] = m.a;
  p[4] = m.b;
#endif
  ++events;
  // The destination may be shared. Retain the sending track internally so
  // overlapping presses of the same key can be released in either order.
  const unsigned source = 1 + x[Output] + (x[Instrument] ? 2 * o.track : 0);
  static_cast<r76::Deck *>(ctx)->send(m.status, m.a, m.b, source);
}
unsigned stats[10];
extern "C" const char *rehearse() {
  static r76::Deck deck;
  deck.reset();
  pos = frame = events = peak = 0;
  bad = false;
  memset(stats, 0, sizeof stats);
  if (!playing.length || !mini::score::load(song, cues, read) ||
      pos != playing.length)
    return "song";
  const auto &t = r65::session.edit;
  const auto *x = t.extension;
  if (!x[Instrument]) {
    if (!bank.generation || !fetch(bank, "set.mmi", r76::mmi, sizeof r76::mmi))
      return "assets";
#ifndef R91_PAGED
    for (unsigned i = 0; i < 12; i++)
      if (!fetch(bank, samples[i], r76::originals + r76::offsets[i],
                 r76::offsets[i + 1] - r76::offsets[i]))
        return "assets";
#endif
    if (!deck.mount(r76::Mounted))
      return "assets";
  }
  deck.send(r76::Ember, !x[Insert]);
  song.attach({&deck, deliver});
  song.play();
  const unsigned end = x[Score] ? length : 230400;
  int lp = 0;
  for (; frame < end; frame += 64) {
    song.advance(64);
    deck.tick();
    for (unsigned i = 0; i < 64; i++) {
      int y = deck.player.left[i];
#ifdef R91_HOST
      raw[frame + i] = y;
#endif
      if (x[Insert]) {
        lp += (y - lp) / (1 << x[Cutoff]);
        y = lp;
      }
      y = y * t.level / 100;
      peak = std::max(peak, unsigned(y < 0 ? -y : y));
#ifdef R91_HOST
      finalMix[frame + i] = int16_t(y);
#endif
    }
  }
  auto &m = deck.meter;
  stats[0] = frame;
  stats[1] = events;
  stats[2] = m.attacks;
  stats[3] = peak;
  stats[4] = m.softPeak;
  stats[5] = m.samplePeak;
  stats[6] = m.fallbacks;
  stats[7] = m.errors;
  stats[8] = m.clips;
  stats[9] = m.cuts;
  return bad || !peak || m.errors || m.fallbacks || deck.down || deck.keys.held
             ? "render"
             : "ok";
}
} // namespace restore

#ifdef R91_PAGED
// Capacity fallback for the small board in this offline rehearsal.
// Synchronous setup/replay I/O, never a real-time interrupt handler.
const uint8_t *r76::readPage(unsigned file, unsigned pos, unsigned n) {
  static uint8_t page[samples::PageBytes];
  if (file >= 12 || !n || n > sizeof page ||
      pos > offsets[file + 1] - offsets[file] ||
      n > offsets[file + 1] - offsets[file] - pos)
    return nullptr;
  char p[96];
  restore::path(p, restore::bank, restore::samples[file]);
  FIL f;
  if (f_open(&f, p, FA_READ) != FR_OK)
    return nullptr;
  UINT got = 0;
  bool ok = f_size(&f) == offsets[file + 1] - offsets[file] &&
            f_lseek(&f, pos) == FR_OK && f_read(&f, page, n, &got) == FR_OK &&
            got == n;
  return f_close(&f) == FR_OK && ok ? page : nullptr;
}
#endif
