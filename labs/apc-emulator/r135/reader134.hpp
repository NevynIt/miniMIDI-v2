#pragma once
#include "adapter.hpp"
#include <r134/reader.hpp>
#include <algorithm>
#include <cstdio>

namespace r135 {
// R134 cooperative reader -> R135 resident voices. The catalog owns the
// exact relative paths, mount epoch, folder cursor and one r134::IO. An
// IO implementation must service USB/watchdog and test generation during
// metadata reads. Only PCM delivery below has a one-chunk-per-poll bound.
inline State translate(r134::Error e) {
  using E = r134::Error;
  switch (e) {
  case E::ok:
    return State::Done;
  case E::io:
    return State::Failed;
  case E::empty:
    return State::Empty;
  case E::path:
    return State::BadPath;
  case E::changed:
    return State::Changed;
  case E::missing:
    return State::Missing;
  case E::unsupported:
    return State::Unsupported;
  case E::ordinal:
    return State::NoProgram;
  case E::limit:
    return State::Full;
  case E::cancelled:
    return State::TimedOut;
  default:
    return State::BadData;
  }
}
template <class Catalog> struct Reader134 {
  Catalog catalog;
  r134::Reader reader;
  r134::Selection inactive;
  samples::Index map;
  r134::Info entries[pageSize];
  r134::IO io{};
  Query q{};
  Page *page = nullptr;
  Program *dest = nullptr;
  unsigned index = 0, zone = 0, copied = 0, total = 0, reads = 0;
  u32 nextChunk = 0;
  bool folder = false, staged = false;
  State error = State::Pending;
  void init() { catalog.init(); }
  void begin(const Query &request, Page &out, Program *slot, u32 now) {
    q = request;
    io = catalog.io();
    page = &out;
    dest = slot;
    error = State::Pending;
    nextChunk = now;
    staged = false;
    const char *name = catalog.resolve(q.op == Op::Load ? q.id.source : q.at.folder);
    folder = q.op == Op::List && name && !r134::suffix(name, ".sf2");
    if (folder) {
      catalog.begin(q, out, nullptr, now);
      return;
    }
    if (!name || !r134::validPath(name)) {
      error = name ? State::BadPath : State::Missing;
      return;
    }
    if (q.op == Op::List)
      index = q.at.row / pageSize * pageSize;
    else
      index = 0;
  }
  void cancel() {
    catalog.cancel();
    page = nullptr;
    dest = nullptr;
  }
  Notice presets() {
    const char *name = catalog.resolve(q.at.folder);
    if (!name)
      return {q.generation, State::Missing};
    unsigned n = 0;
    auto e = reader.page(io, name, index, q.generation, entries, pageSize, n);
    if (e != r134::Error::ok)
      return {q.generation, translate(e)};
    if (!n || !entries[0].count || entries[0].count > 65536)
      return {q.generation, State::Full};
    unsigned wanted = q.at.row;
    if (q.op == Op::Find || q.op == Op::Bank) {
      // SF2 ordinals and Bank:Program need not be dense or sorted.
      const unsigned bank = unsigned(std::clamp(int(q.id.bank) + q.delta, 0, 65535));
      unsigned match = n;
      for (unsigned j = 0; j < n; ++j)
        if (entries[j].bank == bank && entries[j].program == q.id.program) {
          match = j;
          break;
        }
      if (match == n) {
        index += n;
        if (index >= entries[0].count)
          return {q.generation, State::NoProgram};
        page->first = page->count = 0;
        page->total = entries[0].count;
        return {q.generation, State::More, 100 * index / page->total, q.at.row};
      }
      wanted = index + match;
    }
    page->first = index;
    page->count = n;
    page->total = entries[0].count;
    for (unsigned j = 0; j < n; ++j) {
      auto &d = page->items[j];
      auto &it = entries[j];
      d.id = {q.at.folder, u16(index + j), it.bank, it.program, Kind::Preset};
      std::snprintf(d.name, sizeof d.name, "%s", it.title);
    }
    return {q.generation, State::Done, 100, wanted};
  }
  State prepare() {
    auto id = q.id;
    auto name = catalog.resolve(id.source);
    if (!name || !dest)
      return State::Missing;
    if ((id.kind == Kind::Preset && !r134::suffix(name, ".sf2")) ||
        (id.kind == Kind::DS && (!r134::suffix(name, ".dspreset") || id.ordinal)) ||
        (id.kind != Kind::Preset && id.kind != Kind::DS))
      return State::BadData;
    auto e = reader.load(io, name, id.ordinal, q.generation, inactive);
    if (e != r134::Error::ok)
      return translate(e);
    if (inactive.generation != q.generation || inactive.ordinal != id.ordinal ||
        std::strcmp(name, inactive.path) || !map.open(inactive.image, inactive.bytes))
      return State::BadData;
    if (id.kind == Kind::Preset &&
        (inactive.info.program != id.program || inactive.info.bank != id.bank))
      return State::NoProgram;
    if (!inactive.zones || inactive.zones > maxZones)
      return State::Full;
    dest->id = id;
    dest->count = inactive.zones;
    dest->shortened = false;
    dest->reduced = inactive.warnings != 0;
    dest->used = 0;
    for (unsigned i = 0; i < inactive.zones; ++i) {
      auto &z = map.zones[i];
      if (z.bits != 16 || z.channels != 1 || z.trigger || z.length != 1 || z.loop ||
          z.cents % 100 || z.cents < -4800 || z.cents > 4800)
        return State::Unsupported;
      unsigned frames = std::min<unsigned>(z.frames, capacity / inactive.zones);
      dest->shortened |= frames != z.frames;
      dest->reduced |= z.pan || z.attack > 1 || z.sustain != 32767;
      dest->zone[i] = {u16(dest->used), u16(frames),           z.lo,   z.hi,      z.low, z.high,
                       z.root,          int8_t(z.cents / 100), z.gain, z.release, z.rate};
      dest->used += frames;
    }
    zone = copied = total = 0;
    staged = true;
    return State::More;
  }
  Notice poll(u32 now) {
    if (error != State::Pending)
      return {q.generation, error};
    if (folder)
      return catalog.poll(now);
    if (!io.current(q.generation))
      return {q.generation, State::TimedOut};
    if (q.op != Op::Load)
      return presets();
    if (!staged)
      return {q.generation, prepare()};
    if (int32_t(now - nextChunk) < 0)
      return {q.generation, State::Pending};
    const auto &z = map.zones[zone];
    const auto &out = dest->zone[zone];
    unsigned n = std::min<unsigned>(r134::Chunk, 2 * out.frames - copied);
    auto ptr = reinterpret_cast<u8 *>(dest->pcm + out.offset) + copied;
    if (!inactive.read(io, {z.file, unsigned(z.offset) + copied, n}, ptr)) {
      auto checked = inactive.verify(io);
      return {q.generation, checked == r134::Error::ok ? State::Failed : translate(checked)};
    }
    nextChunk = now + catalog.spacingUs();
    ++reads;
    total += n;
    copied += n;
    if (copied == unsigned(out.frames) * 2) {
      ++zone;
      copied = 0;
      if (zone == dest->count) {
        // The XML source can change independently of its referenced WAVs.
        r134::Stamp stamp{};
        if (!io.stat(io.ctx, inactive.path, stamp))
          return {q.generation, State::Missing};
        if (!(stamp == inactive.source))
          return {q.generation, State::Changed};
        return {q.generation, translate(inactive.verify(io)), 100};
      }
    }
    return {q.generation, State::More, 100 * total / (dest->used * 2)};
  }
};
} // namespace r135
