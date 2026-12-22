#pragma once
#include "kit.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>

namespace live {
using byte = uint8_t;
inline int limit(int x, int max = 127) { return std::clamp(x, 0, max); }
inline constexpr int N = 8, Rows = 5, Length = 32;
inline constexpr const char *names[] = {"Kit",  "Bass", "Reed",  "Pad",
                                        "Lead", "Bell", "Pluck", "Organ"};
inline constexpr const char *inputs[] = {"Keys", "Guest", "Seq", "USB", "Pads"};
inline constexpr const char *buses[] = {"Main", "Cue", "Print", "X in", "Y in"};
inline constexpr byte colours[] = {5, 9, 21, 49, 37, 53, 13, 29};
inline constexpr byte kitRoot = 60;
inline constexpr byte roots[] = {kitRoot, 38, 62, 50, 69, 74, 57, 65};
constexpr int maxHits = 4;
struct Step {
  byte key = 0, vel = 0;
};
struct Hits {
  Step notes[maxHits]{};
  int count = 0;
  int find(int key) const {
    for (int j = 0; j < count; ++j)
      if (drumIndex(notes[j].key) == drumIndex(key))
        return j;
    return -1;
  }
  bool put(Step a, bool removeMatch) {
    auto j = find(a.key);
    if (j >= 0 && removeMatch) {
      --count;
      for (; j < count; ++j)
        notes[j] = notes[j + 1];
      notes[count] = {};
    } else if (j >= 0)
      notes[j] = a;
    else if (count < maxHits)
      notes[count++] = a;
    else
      return false;
    return true;
  }
};
struct Clip {
  Step steps[Length];
};
struct Strip {
  byte volume = 86, pan = 64, x = 72, y = 64, program = 1, tone = 74,
       attack = 5, release = 42;
  byte mute = 0, solo = 0;
};
struct Matrix {
  byte wet[5]{}, dry[5]{}, source[8]{}, sink[8]{};
  bool connected(int row, int t) const {
    return (wet[row] | dry[row]) & (1 << t);
  }
  bool original(int row, int t) const { return dry[row] & (1 << t); }
  void toggle(int r, int t) {
    byte bit = 1 << t;
    if (connected(r, t)) {
      wet[r] &= ~bit;
      dry[r] &= ~bit;
    } else
      wet[r] |= bit;
  }
  void tap(int r, int t) {
    if (connected(r, t)) {
      wet[r] ^= 1 << t;
      dry[r] ^= 1 << t;
    }
  }
};
struct DrumLayers {
  // The first hit occupies the ordinary note slot. The others coincide.
  Clip extra[maxHits - 1][Rows]{};
  byte legacy[4]{}; // v2 stored its four track defaults here.
};
struct Song {
  Clip clip[N][Rows]{};
  Strip strip[N]{};
  Matrix midi, audio;
  byte master = 83, tempo = 112, kit = 0;
  byte slot[N]{}, stopped[N]{};
  DrumLayers drums{};
  Clip &part(int t, int s, int lane) {
    return t || !lane ? clip[t][s] : drums.extra[lane - 1][s];
  }
  const Clip &part(int t, int s, int lane) const {
    return t || !lane ? clip[t][s] : drums.extra[lane - 1][s];
  }
  Hits hits(int t, int s, int k) const {
    Hits out;
    for (int j = 0; j < (t ? 1 : maxHits); ++j) {
      auto a = part(t, s, j).steps[k];
      if (a.vel)
        out.notes[out.count++] = a;
    }
    return out;
  }
  void setHits(int s, int k, const Hits &hits) {
    for (int j = 0; j < maxHits; j++)
      part(0, s, j).steps[k] = hits.notes[j];
  }
};
struct Snapshot {
  byte magic[4] = {'A', 'P', 'C', 3};
  char name[13]{};
  Song song{};
  uint32_t hash = 0;
  static constexpr size_t oldPayload() {
    return offsetof(Snapshot, song) + offsetof(Song, drums);
  }
  uint32_t digest(size_t bytes = offsetof(Snapshot, hash)) const {
    uint32_t x = 2166136261u;
    auto p = reinterpret_cast<const byte *>(this);
    for (unsigned i = 0; i < bytes; i++)
      x = (x ^ p[i]) * 16777619u;
    return x;
  }
  bool restore() {
    if (!memcmp(magic, "APC\1", 4)) {
      // v1 had a single Kit lane with literal notes. Keep those notes fixed.
      uint32_t stored;
      memcpy(&stored, reinterpret_cast<const byte *>(this) + oldPayload(), 4);
      if (stored != digest(oldPayload()))
        return false;
      song.drums = {};
      magic[3] = 3;
      hash = digest();
    } else if (!memcmp(magic, "APC\2", 4)) {
      if (hash != digest())
        return false;
      // Freeze every former reference to a track default as a literal hit.
      for (int s = 0; s < Rows; ++s)
        for (int k = 0; k < Length; ++k) {
          Hits fixed;
          for (int j = 0; j < maxHits; ++j) {
            auto a = song.part(0, s, j).steps[k];
            if (a.key == 128)
              a.key = song.drums.legacy[j];
            if (a.vel)
              fixed.put(a, false);
          }
          song.setHits(s, k, fixed);
        }
      memset(song.drums.legacy, 0, sizeof song.drums.legacy);
      magic[3] = 3;
      hash = digest();
    }
    return valid();
  }
  bool valid() const {
    if (memcmp(magic, "APC\3", 4) || name[12] || !name[0] || hash != digest())
      return false;
    for (char c : name)
      if (c && c != ' ' && !(c >= 'A' && c <= 'Z') && !(c >= '0' && c <= '9'))
        return false;
    if (song.tempo < 50 || song.tempo > 200 || song.kit > 7 ||
        song.master > 127)
      return false;
    for (int t = 0; t < N; t++) {
      const auto &s = song.strip[t];
      if (s.volume > 127 || s.pan > 127 || s.x > 127 || s.y > 127 ||
          s.program >= 8 || s.tone > 127 || s.attack > 127 || s.release > 127 ||
          song.slot[t] >= Rows)
        return false;
      for (int d = 0; d < (t ? 1 : maxHits); d++) {
        for (int s = 0; s < Rows; s++)
          for (auto e : song.part(t, s, d).steps)
            if (e.key > 127 || e.vel > 127)
              return false;
      }
      for (auto *m : {&song.audio, &song.midi})
        if (m->source[t] > 4 || m->sink[t] > 4)
          return false;
    }
    for (int r = 0; r < Rows; r++)
      for (auto *m : {&song.audio, &song.midi})
        if (m->wet[r] & m->dry[r])
          return false;
    return true;
  }
};
} // namespace live
