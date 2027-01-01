#include "song.hpp"

namespace song {
static u32 le16(const u8* p) { return p[0] | (u32(p[1]) << 8); }
static u32 le32(const u8* p) { return le16(p) | (le16(p + 2) << 16); }

// The host mounts both files before Init. Only a fully prepared pair can play.
int prepare(i32* s, mm::FileView score, mm::FileView sample) {
  if (!score.size()) return MissingSong;
  const u8* p = score.read(0, 12);
  if (!p || p[0] != 'M' || p[1] != 'M' || p[2] != 'S' || p[3] != '1')
    return InvalidSong;
  u32 length = le32(p + 4), count = le16(p + 8), samples = le16(p + 10);
  if (length < mm::frames || length > 60 * mm::rate || !count ||
      count > maxEvents || score.size() != 12 + count * 8) return InvalidSong;

  // R243's sorted cue window, specialized to channel 1, notes and CC7.
  // Disallow overlapping attacks on the same key so releases are unambiguous.
  u32 last = 0, held = 0;
  for (u32 i = 0; i < count; ++i) {
    const u8* e = score.read(12 + i * 8, 8);
    if (!e) return InvalidSong;
    u32 at = le32(e), status = e[4], a = e[5], b = e[6];
    if (at < last || at >= length || b > 127 || e[7]) return InvalidSong;
    if (status == 0xb0) {
      if (a != 7) return InvalidSong;
    } else {
      if ((status != 0x80 && status != 0x90) || a < lowestKey || a > highestKey)
        return InvalidSong;
      u32 bit = 1u << (a - lowestKey);
      bool on = status == 0x90 && b;
      if (on == bool(held & bit)) return InvalidSong;
      held ^= bit;
    }
    s[Events + i * 2] = at;
    s[Events + i * 2 + 1] = (status << 16) | (a << 8) | b;
    last = at;
  }
  if (held) return InvalidSong;

  if (!sample.size()) return MissingSample;
  if (samples < 2 || samples > maxSamples || sample.size() != samples * 2)
    return InvalidSample;
  const u8* data = sample.read(0, sample.size());
  if (!data) return InvalidSample;
  for (u32 i = 0; i < samples; ++i) {
    i32 raw = le16(data + 2 * i);
    s[Pcm + i] = raw < 32768 ? raw : raw - 65536;
  }
  s[Length] = length;
  s[EventCount] = count;
  s[SampleCount] = samples;
  return 0;
}
}
