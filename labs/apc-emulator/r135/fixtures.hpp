#pragma once
#include "adapter.hpp"
#include "labs/dsp-vm/sampler/player.hpp"
#include <cstdio>

namespace r135::fixture {
#if defined(PICO_ON_DEVICE) && PICO_ON_DEVICE
#define R135_FLASH __attribute__((section(".flashdata.library")))
#else
#define R135_FLASH
#endif
#include "library.inc"
#undef R135_FLASH

// Exact paths stand in for the volume owner's intern table. The first
// three shortcuts resolve to the original R46 paths inside NIGHT 8.
enum Source : u32 {
  Root,
  Reed,
  Halo,
  Pocket,
  Atlas,
  Sessions,
  Night,
  Kept,
  Take,
  East,
  West,
  AliasEast,
  AliasWest,
  Unknown
};
inline constexpr const char *path[] = {
    "",
    "NIGHT 8/Keys/Reed.sf2",
    "NIGHT 8/Bells/Halo.dspreset",
    "NIGHT 8/Kit/Pocket.dspreset",
    "Night Atlas.sf2",
    "Sessions",
    "Sessions/After midnight",
    "Sessions/After midnight/Kept",
    "Sessions/After midnight/Kept/Stage recordings",
    "Sessions/After midnight/Kept/Stage recordings/Late summer concert room East",
    "Sessions/After midnight/Kept/Stage recordings/Late summer concert room West",
    "Sessions/After midnight/Kept/Stage recordings/Late summer concert room East/Reed.sf2",
    "Sessions/After midnight/Kept/Stage recordings/Late summer concert room West/Reed.sf2",
    "Unsupported.dspreset"};
inline bool soundfont(u32 s) {
  return s == Reed || s == Atlas || s == AliasEast || s == AliasWest;
}
inline unsigned count(u32 s) {
  switch (s) {
  case Root:
    return 6;
  case Take:
    return 2;
  case Atlas:
    return 384;
  default:
    return 1;
  }
}
struct Reader {
  samples::Index night{}, atlas{};
  bool valid = false, absent = false, stuck = false, failNext = false, corruptNext = false;
  bool active = false, injectStale = false;
  unsigned delay = 34000, reads = 0, bytes = 0, cancelled = 0, chunks = 0;
  u32 due = 0, previous = 0;
  Query q{};
  Page *page = nullptr;
  Program *dest = nullptr;
  State error = State::Pending;
  unsigned cursor = 0, fileIndex = 0, offset = 0, crc = ~0u, totalBytes = 0, loaded = 0;
  unsigned files[10]{}, nfiles = 0, preset = 0;
  const samples::Index *index = nullptr;

  void init() {
    valid = night.open(nightMMI, sizeof nightMMI) && atlas.open(atlasMMI, sizeof atlasMMI) &&
            night.head->files == 12 && night.head->programs == 3 && atlas.head->files == 1 &&
            atlas.head->programs == 384;
  }
  static Item make(Kind k, u32 id, const char *name) {
    Item it;
    it.id = {id, 0, 0, 0, k};
    std::snprintf(it.name, sizeof it.name, "%s", name);
    return it;
  }
  Item item(u32 folder, unsigned row) const {
    switch (folder) {
    case Root:
      switch (row) {
      case 0:
        return make(Kind::SF2, Reed, "Reed.sf2");
      case 1:
        return make(Kind::DS, Halo, "Halo.dspreset");
      case 2:
        return make(Kind::DS, Pocket, "Pocket.dspreset");
      case 3:
        return make(Kind::SF2, Atlas, "Night Atlas.sf2");
      case 4:
        return make(Kind::Folder, Sessions, "Sessions");
      default:
        return make(Kind::DS, Unknown, "Unsupported.dspreset");
      }
    case Sessions:
      return make(Kind::Folder, Night, "After midnight");
    case Night:
      return make(Kind::Folder, Kept, "Kept");
    case Kept:
      return make(Kind::Folder, Take, "Stage recordings");
    case Take:
      return row ? make(Kind::Folder, West, "Late summer concert room West")
                 : make(Kind::Folder, East, "Late summer concert room East");
    case East:
    case West:
      return make(Kind::SF2, folder == East ? AliasEast : AliasWest, "Reed.sf2");
    default:
      const auto &idx = folder == Atlas ? atlas : night;
      const auto &p = idx.programs[row];
      auto it = make(Kind::Preset, folder, idx.text(p.title));
      it.id.ordinal = u16(row);
      it.id.bank = p.bank;
      it.id.program = p.program;
      return it;
    }
  }

  void stage() {
    auto id = q.id;
    bool multi = id.source == Atlas;
    if (id.source == Unknown) {
      error = State::Unsupported;
      return;
    }
    if (!soundfont(id.source) && id.source != Halo && id.source != Pocket) {
      error = State::Missing;
      return;
    }
    index = multi ? &atlas : &night;
    preset = multi ? id.ordinal : id.source == Pocket ? 2 : id.source == Halo ? 1 : 0;
    if (preset >= index->head->programs) {
      error = State::NoProgram;
      return;
    }
    const auto &p = index->programs[preset];
    if (soundfont(id.source) && (p.program != id.program || p.bank != id.bank ||
                                 id.kind != Kind::Preset || id.ordinal != preset)) {
      error = State::NoProgram;
      return;
    }
    loaded = offset = fileIndex = nfiles = totalBytes = 0;
    crc = ~0u;
    dest->id = id;
    dest->count = dest->used = 0;
    dest->shortened = dest->reduced = false;
    // The verified R46 MMI links loose WAVs. Read and verify their XML too.
    if (id.source == Halo)
      files[nfiles++] = 1;
    if (id.source == Pocket)
      files[nfiles++] = 3;
    if (!p.count || p.count > maxZones) {
      error = State::Full;
      return;
    }
    for (unsigned i = 0; i < p.count; i++) {
      auto &z = index->zones[p.first + i];
      if (z.bits != 16 || z.channels != 1 || z.cents % 100 || z.cents < -4800 ||
          z.cents > 4800 || z.loop || z.trigger || z.length != 1) {
        error = State::Unsupported;
        return;
      }
      // Share the fixed window fairly across all eight kit regions.
      unsigned n = std::min<unsigned>(z.frames, capacity / p.count);
      dest->shortened |= n != z.frames;
      dest->reduced |= z.pan || z.attack > 1 || z.sustain != 32767;
      dest->zone[i] = {u16(dest->used),       u16(n), z.lo,      z.hi,  z.low, z.high, z.root,
                       int8_t(z.cents / 100), z.gain, z.release, z.rate};
      ++dest->count;
      dest->used += n;
      bool seen = false;
      for (unsigned j = 0; j < nfiles; ++j)
        seen |= files[j] == z.file;
      if (!seen)
        files[nfiles++] = z.file;
    }
    for (unsigned i = 0; i < nfiles; i++) {
      auto f = files[i];
      if (index->files[f].size != (multi ? sizeof atlasSource : sizes[f])) {
        error = State::BadData;
        return;
      }
      totalBytes += index->files[f].size;
    }
  }
  void begin(const Query &request, Page &out, Program *slot, u32 now) {
    q = request;
    active = true;
    error = valid ? State::Pending : State::BadData;
    page = &out;
    dest = slot;
    if (q.op == Op::Load) {
      if (valid)
        stage();
      due = now + delay;
      return;
    }
    due = now + 1000;
    if (!valid)
      return;
    cursor = q.at.row;
    unsigned total = count(q.at.folder);
    if (q.op == Op::Find || q.op == Op::Bank) {
      if (!soundfont(q.at.folder)) {
        error = State::NoProgram;
        return;
      }
      // These pinned banks have 128 contiguous programs per bank.
      // An arbitrary provider resolves the actual SF2 phdr records.
      if (q.op == Op::Bank) {
        auto bank = std::clamp(int(cursor / 128) + q.delta, 0, int((total - 1) / 128));
        cursor = unsigned(bank) * 128 + cursor % 128;
      } else {
        cursor = unsigned(q.id.bank) * 128 + q.id.program;
        if (cursor >= total || item(q.at.folder, cursor).id.bank != q.id.bank ||
            item(q.at.folder, cursor).id.program != q.id.program) {
          error = State::NoProgram;
          return;
        }
      }
    }
    cursor = std::min(total - 1, cursor);
    out.first = cursor / pageSize * pageSize;
    out.total = total;
    out.count = 0;
  }
  void cancel() {
    if (active) {
      ++cancelled;
      previous = q.generation;
      active = false;
    }
    dest = nullptr;
    page = nullptr;
  }
  Notice poll(u32 now) {
    if (injectStale && previous) {
      injectStale = false;
      return {previous, State::Done, 100};
    }
    auto finish = [&](State status) {
      active = false;
      return Notice{q.generation, status, 100, cursor};
    };
    if (!active || int32_t(now - due) < 0 || stuck)
      return {q.generation, State::Pending};
    if (absent)
      return finish(State::Missing);
    if (error != State::Pending)
      return finish(error);
    if (q.op != Op::Load) {
      unsigned limit = std::min<unsigned>(pageSize, page->total - page->first);
      unsigned upto = std::min(limit, page->count + 4);
      while (page->count < upto) {
        auto i = page->count++;
        page->items[i] = item(q.at.folder, page->first + i);
      }
      due = now + 4000;
      if (page->count == limit)
        return finish(State::Done);
      return {q.generation, State::More, 100 * page->count / limit, cursor};
    }
    if (failNext) {
      failNext = false;
      return finish(State::Missing);
    }
    // A single, bounded completion. Timing models R103, never sleeps.
    const unsigned f = files[fileIndex];
    const auto &file = index->files[f];
    const auto *src = (q.id.source == Atlas ? atlasSource : originals[f]);
    unsigned n = std::min<unsigned>(2048u, file.size - offset);
    crc = samples::update(crc, src + offset, n);
    for (unsigned j = 0; j < dest->count; ++j) {
      auto &z = index->zones[index->programs[preset].first + j];
      if (z.file != f)
        continue;
      auto &target = dest->zone[j];
      unsigned lo = std::max<unsigned>(offset, z.offset),
               hi = std::min<unsigned>(offset + n, z.offset + target.frames * 2u);
      if (hi > lo)
        std::memcpy(reinterpret_cast<u8 *>(dest->pcm + target.offset) + (lo - z.offset),
                    src + lo, hi - lo);
    }
    ++reads;
    bytes += n;
    loaded += n;
    offset += n;
    if (offset == file.size) {
      if (corruptNext) {
        crc ^= 1;
        corruptNext = false;
      }
      if (~crc != file.crc)
        return finish(State::BadData);
      crc = ~0u;
      offset = 0;
      if (++fileIndex == nfiles)
        return finish(State::Done);
    }
    due = now + delay;
    return {q.generation, State::More, 100 * loaded / totalBytes};
  }
};
} // namespace r135::fixture
