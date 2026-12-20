#pragma once
#include "../studio/project.hpp"
#include "mini/cues.hpp"

// SQC1 wraps the existing SQP1 musical payload. Both streams are LE, forward
// only, with at most 29 bytes per call. Store definitions, never playback state.
namespace mini::score {
using studio::score_io::Packet;
using studio::score_io::Read;
using studio::score_io::Write;
constexpr uint32_t magic = 0x31435153; // SQC1
constexpr unsigned headerBytes = 11, cueBytes = 23;
constexpr unsigned maxBytes = headerBytes + CueTrack::maxCues * cueBytes + studio::score_io::maxBytes;

inline bool save(const Sequencer &s, Write write) {
  const CueTrack *track = s.cues();
  if (!write || !track || s.transport().freeTake) return false;
  Packet w;
  w.u32(magic);
  w.u32(track->length());
  w.u8(track->loops());
  w.u16(track->rows());
  if (!w.send(write, headerBytes)) return false;
  for (int i = 0; i < track->rows(); ++i) {
    CueRow r;
    if (!track->row(i, r)) return false;
    const Cue &c = r.cue;
    w.u32(r.id);
    w.u32(c.at);
    w.u8(unsigned(c.kind));
    w.u16(c.target);
    w.u32(c.value + 10000);
    w.u32(c.duration);
    w.u16(c.endValue + 10000);
    w.u16(c.intervals);
    if (!w.send(write, cueBytes)) return false;
  }
  return studio::saveScore(s, write);
}

// Use an idle target. The caller owns framing and checks the total length.
inline bool load(Sequencer &s, CueTrack &track, Read read) {
  Packet r;
  if (!read || !r.receive(read, headerBytes) || r.u32() != magic) return false;
  const Tick length = r.u32();
  const unsigned loop = r.u8(), count = r.u16();
  if (loop > 1 || count > CueTrack::maxCues) return false;
  s.reset();
  track.clear();
  if (!track.span(length, loop)) return false;
  for (unsigned i = 0; i < count; ++i) {
    if (!r.receive(read, cueBytes)) return false;
    const Id id = r.u32();
    Cue c{};
    c.at = r.u32();
    c.kind = CueKind(r.u8());
    c.target = r.u16();
    const auto value = r.u32();
    if (!id || value > 310000) return false;
    c.value = int(value) - 10000;
    c.duration = r.u32();
    c.endValue = int(r.u16()) - 10000;
    c.intervals = r.u16();
    if (!track.add(c, id)) return false;
  }
  if (!studio::loadScore(s, read)) return false;
  s.bind(&track);
  return true;
}
} // namespace mini::score
