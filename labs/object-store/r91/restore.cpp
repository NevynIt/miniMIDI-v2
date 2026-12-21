// One service for the two board profiles, native test and WebAssembly. Only
// explicit capture, save and boot use FatFs writes. The renderer is separate.
#include "restore.hpp"
#include "ff.h"
#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace restore {
#include "fixtures.hpp"
using namespace r65;
static_assert(sizeof(Tone) == 20 && sizeof(morning) < MaxSong &&
              nightBytes <= MaxSong);
Song playing, candidate;
Saved bank;
unsigned revision, dependencies;
bool planned;
static struct Plan {
  Saved snapshot;
  Tone old, next;
  unsigned revision, volume, lanes;
  bool full;
} plan;
static char text[1024], check[1024];

static Tone yesterday() {
  // Exactly R65's second JAZZ 90 revision plus explicit control bindings.
  return {72, 1, 2, 1, {91, 1, 0, 0, 0, 0, 1, 9, 7, 10, 91, 0, 1, 2, 0, 0}};
}
#ifdef R91_SEED
static Tone sunrise() {
  return {58, 0, 1, 3, {91, 0, 1, 1, 3, 4, 6, 11, 74, 71, 11, 0, 1, 2, 1, 0}};
}
#endif
unsigned route(unsigned track) {
  auto x = session.edit.extension;
  return x[Channel + x[Bind + track]];
}

void path(char (&p)[96], const Saved &s, const char *tail) {
  // Name has already passed R65's validator. Paths are fixture constants.
  std::snprintf(p, sizeof p, "Sets/%s/%c/%s", s.name, s.side(), tail);
}

bool fetch(const Saved &s, const char *file, void *dst, unsigned n) {
  char p[96];
  path(p, s, file);
  FIL f;
  if (f_open(&f, p, FA_READ) != FR_OK)
    return false;
  UINT got = 0;
  bool ok = f_size(&f) == n && f_read(&f, dst, n, &got) == FR_OK && got == n;
  return f_close(&f) == FR_OK && ok;
}

static bool write(const Saved &s, const char *file, const void *src,
                  unsigned n) {
  char p[96];
  path(p, s, file);
  FIL f;
  if (f_open(&f, p, FA_CREATE_ALWAYS | FA_WRITE) != FR_OK)
    return false;
  UINT put = 0;
  bool ok = f_write(&f, src, n, &put) == FR_OK && put == n;
  return f_close(&f) == FR_OK && ok;
}

static unsigned size(const Tone &t) {
  return t.extension[Score] ? nightBytes : sizeof morning;
}
static uint32_t hash(const Tone &t) {
  return t.extension[Score] ? nightCrc : dayCrc;
}
static bool validSong(const Tone &t, const Song &song) {
  return song.length == size(t) && crc32(song.bytes, song.length) == hash(t);
}
static bool readSong(const Saved &s, Song &song) {
  song.length = size(s.tone);
  return fetch(s, "song.sqc", song.bytes, song.length) &&
         validSong(s.tone, song);
}

// Only the song and its binding change for a selective restore. The remaining
// fields also have an independent machine-readable representation on the card.
unsigned describe(char *dst, unsigned n, const Tone &t) {
  const auto *x = t.extension;
  const char *ports[] = {"musical", "pc", "keys", "aux"};
  int bytes = std::snprintf(
      dst, n,
      "{\"format\":\"miniMIDI.rig\",\"version\":1,"
      "\"song\":{\"path\":\"song.sqc\",\"crc32\":\"%08x\",\"bytes\":%u,"
      "\"title\":\"%s\",\"binding\":[%u,%u,%u]},"
      "\"instrument\":\"%s\",\"programs\":[%s],\"channels\":[%u,%u,%u],"
      "\"output\":\"%s\",\"controls\":[%u,%u,%u],"
      "\"effect\":\"%s\",\"filterShift\":%u,\"level\":%u,"
      "\"monitor\":\"%s\",\"record\":\"%s\",\"start\":\"%s\","
      "\"clock\":\"internal\",\"send\":false,\"remote\":false,"
      "\"playOnLoad\":false,\"armOnLoad\":false}\n",
      unsigned(hash(t)), size(t), x[Score] ? "Night 8" : "Daybreak", x[Bind],
      x[Bind + 1], x[Bind + 2], x[Instrument] ? "Soft Keys" : "R46 sampler",
      x[Instrument] ? "3,3,3" : "0,1,2", x[Channel] + 1, x[Channel + 1] + 1,
      x[Channel + 2] + 1, x[Output] ? "aux" : "main", x[CC], x[CC + 1],
      x[CC + 2], x[Insert] ? "Low-pass" : "Ember", x[Cutoff], t.level,
      ports[t.monitor], ports[t.record], t.first ? "firstNote" : "play");
  return bytes > 0 && unsigned(bytes) < n ? unsigned(bytes) : 0;
}

static bool transfer(const Saved &from, const Saved *to, BaseTransfer base) {
  const Saved &s = to ? *to : from;
  const auto &t = s.tone;
  if (!t.extension[Instrument]) {
    // A sampler snapshot is self-contained, including original programs,
    // index, manifest, setup, license, ordered events and the SQC1 score.
    if (to && (!bank.generation || !validSong(t, playing)))
      return false;
    if (!base(to ? bank : s, to))
      return false;
  } else if (to) {
    // Reusing an inactive sampler slot must not leave a misleading second
    // manifest in the new generation. Only known snapshot-owned paths.
    auto remove = [&](const char *name) {
      char p[96];
      path(p, s, name);
      auto r = f_unlink(p);
      return r == FR_OK || r == FR_NO_FILE;
    };
    for (auto f : samples)
      if (!remove(f))
        return false;
    for (auto f : {"manifest.json", "set.mmi", "events.json", "setup.lua",
                   "LICENSE.txt"})
      if (!remove(f))
        return false;
    if (!validSong(t, playing) ||
        !write(s, "song.sqc", playing.bytes, playing.length))
      return false;
  } else {
    // Verification must not overwrite either the editor or its preview.
    if (!fetch(s, "song.sqc", candidate.bytes, size(t)) ||
        crc32(candidate.bytes, size(t)) != hash(t))
      return false;
  }
  const auto n = describe(text, sizeof text, t);
  if (!n)
    return false;
  return to ? write(s, "RIG.JSON", text, n)
            : fetch(s, "RIG.JSON", check, n) && !memcmp(check, text, n);
}

void invalidate() {
  planned = false;
  dependencies = 0;
  cancel();
}
const char *result(Result r) {
  switch (r) {
  case Result::Ok:
    return "ok";
  case Result::Uncertain:
    return "uncertain";
  case Result::ReadOnly:
    return "readOnly";
  case Result::Invalid:
    return "invalid";
  case Result::Missing:
    return "missing";
  case Result::Dirty:
    return "dirty";
  case Result::Stale:
    return "stale";
  case Result::Confirm:
    return "confirm";
  case Result::Full:
    return "full";
  case Result::BuiltIn:
    return "builtIn";
  case Result::Replace:
    return "replace";
  case Result::New:
    return "new";
  default:
    return "failed";
  }
}

unsigned proposed(char *buf, unsigned n) {
  return planned ? describe(buf, n, plan.next) : 0;
}
extern "C" const char *mounted(uint32_t volume, bool restart, bool writable) {
  invalidate();
  auto r = attach(volume, restart, writable);
  if (restart && !refresh() && r == Result::Ok)
    return "invalid";
  return result(r);
}
bool refresh() {
  invalidate();
  ++revision;
  bank = {};
  if (!session.source.generation) {
    playing.length = 0;
    return false;
  }
  auto s = session.source;
  if (!s.tone.extension[Schema])
    s.tone = yesterday();
  if (!readSong(s, playing))
    return false;
  if (!s.tone.extension[Instrument])
    bank = session.source;
  return true;
}
const char *load(const char *name, bool discard) {
  invalidate();
  auto r = r65::load(name, discard);
  if (r != Result::Ok)
    return result(r);
  return refresh() ? "ok" : "invalid";
}
const char *save(bool overwrite) {
  invalidate();
  auto r = r65::preview(Mix);
  if (r != (overwrite ? Result::Replace : Result::New)) {
    cancel();
    return result(r);
  }
  r = confirm(overwrite);
  if (r == Result::Ok && !refresh())
    return "invalid";
  return result(r);
}
const char *boot(const char *name) {
  invalidate();
  return result(choose_boot(name));
}

#ifdef R91_SEED
// Test setup only. Prepare tomorrow's rig on a clean R65 FAT volume.
bool provision() {
  if (r65::load(Night) != Result::Ok)
    return false;
  memcpy(playing.bytes, morning, sizeof morning);
  playing.length = sizeof morning;
  return edit(sunrise()) == Result::Ok && r65::preview(Today) == Result::New &&
         confirm(false) == Result::Ok && choose_boot(Today) == Result::Ok;
}
#endif
bool stage() {
  return !strcmp(restore::load(Night, true), "ok") &&
         edit(yesterday()) == Result::Ok;
}

const char *capture() {
  invalidate();
  if (strcmp(session.source.name, Night) || !validSong(session.edit, playing))
    return "stale";
  auto r = r65::preview(Snapshot);
  if (r != Result::New) {
    cancel();
    return result(r);
  }
  r = confirm(false);
  return r == Result::Ok ? restore::load(Today, false) : result(r);
}

static const char *checkPlan(bool full, unsigned lanes, Plan &next) {
  if (!session.mounted || session.sourceVolume != session.volume)
    return "stale";
  if (!session.source.generation || !session.edit.extension[Schema])
    return "noTarget";
  if (!inspect(Snapshot, next.snapshot))
    return "noSnapshot";
  if (next.snapshot.tone.extension[Score] != 1 ||
      next.snapshot.tone.extension[Instrument] != 0)
    return "invalid";
  // A bad track reference blocks either mode. A missing original does not
  // block a song whose complete destination is the resident Soft Keys.
  if (!readSong(next.snapshot, candidate))
    return "song";
  next.full = full;
  next.lanes = lanes;
  next.volume = session.volume;
  next.revision = revision;
  next.old = session.edit;
  next.next = full ? next.snapshot.tone : next.old;
  if (full) {
    if (!verified(next.snapshot))
      return "assets";
  } else {
    if (!next.old.extension[Instrument])
      return "noTarget";
    auto *x = next.next.extension;
    x[Score] = 1;
    unsigned used = 0;
    for (unsigned track = 0; track < 3; track++) {
      unsigned lane = (lanes >> (4 * track)) & 15;
      if (lane >= 3)
        return "unbound";
      used |= 1u << lane;
      x[Bind + track] = uint8_t(lane);
    }
    if (used != 7 && !(lanes & AllowShared))
      return "collision";
  }
  return "ready";
}
const char *preview(bool full, unsigned lanes) {
  invalidate();
  auto r = checkPlan(full, lanes, plan);
  dependencies = full ? 19 : 1;
  planned = !strcmp(r, "ready");
  return r;
}
const char *apply() {
  if (!planned)
    return "preview";
  planned = false;
  if (session.playing || session.armed)
    return "busy";
  if (!session.mounted || plan.volume != session.volume ||
      plan.revision != revision ||
      memcmp(&plan.old, &session.edit, sizeof(Tone)))
    return "stale";
  Plan fresh{};
  auto r = checkPlan(plan.full, plan.lanes, fresh);
  if (strcmp(r, "ready"))
    return r;
  if (fresh.snapshot.generation != plan.snapshot.generation ||
      memcmp(&fresh.next, &plan.next, sizeof(Tone)))
    return "stale";
  if (edit(fresh.next) != Result::Ok)
    return "invalid";
  playing = candidate;
  if (plan.full)
    bank = fresh.snapshot;
  ++revision;
  return "ok";
}
} // namespace restore

namespace r65 {
bool validExtension(const Tone &t) {
  using namespace restore;
  const auto *x = t.extension;
  if (!*x)
    return true; // unextended R65
  if (x[Schema] != 91 || x[Score] > 1 || x[Instrument] > 1 ||
      x[Insert] != x[Instrument] || x[Output] > 1 || x[Reserved] ||
      (x[Insert] ? (x[Cutoff] < 1 || x[Cutoff] > 6) : x[Cutoff] != 0))
    return false;
  unsigned used = 0, channels = 0;
  for (unsigned i = 0; i < 3; i++) {
    if (x[Channel + i] > 15 || x[CC + i] > 127 || x[Bind + i] >= 3)
      return false;
    used |= 1u << x[Bind + i];
    if (channels & (1u << x[Channel + i]))
      return false;
    channels |= 1u << x[Channel + i];
    if (!x[Instrument] && (x[Bind + i] != i || x[Score] != 1))
      return false;
  }
  // A repeated binding on a saved NIGHT 8 remix is intentional. The synth's
  // physical channel table must still be unique and every track assigned.
  return used == 7 || (x[Instrument] && x[Score]);
}
bool bundle(const Saved &s, const Saved *to, BaseTransfer base) {
  return restore::transfer(s, to, base);
}
} // namespace r65
