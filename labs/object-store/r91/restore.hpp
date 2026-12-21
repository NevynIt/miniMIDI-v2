#pragma once
#include "store.hpp"

namespace restore {
using r65::Result;
using r65::Saved;
using r65::Tone;

// Byte offsets in the RS1 extension. A binding belongs to the song.
// Physical MIDI channels, CC assignments and output belong to the receiving
// rig.
enum Offset {
  Schema,
  Score,
  Instrument,
  Insert,
  Cutoff,
  Channel,
  CC = 8,
  Bind = 11,
  Output = 14,
  Reserved
};
constexpr char Night[] = "NIGHT 8", Snapshot[] = "JAZZ 90",
               Today[] = "DAYBREAK", Mix[] = "REMIX";
constexpr unsigned Identity = 0x210;
// Preview option above the three lane nibbles. Only the bindings are saved.
constexpr unsigned AllowShared = 1u << 12;
constexpr unsigned MaxSong = 7000;
struct Song {
  unsigned length;
  uint8_t bytes[MaxSong];
};
extern Song playing;
extern Saved bank;
extern unsigned revision;
extern bool planned;
extern unsigned dependencies;

bool fetch(const Saved &, const char *, void *, unsigned);
void path(char (&)[96], const Saved &, const char *);
unsigned describe(char *, unsigned, const Tone &);
unsigned proposed(char *, unsigned);
extern "C" const char *action(unsigned op, unsigned arg);
extern "C" const char *mounted(uint32_t volume, bool restart, bool writable);
unsigned route(unsigned track);
bool stage();
const char *capture();
bool provision();
void invalidate();
const char *preview(bool full, unsigned lanes);
const char *apply();
const char *result(Result);
const char *save(bool overwrite);
const char *load(const char *name, bool discard);
const char *boot(const char *name);
bool refresh();
} // namespace restore
