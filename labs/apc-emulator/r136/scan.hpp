#pragma once
namespace lib {
r134::Walker walker;
// Metadata and list/inspect share the one foreground R135 reader.
extern r134::Reader &reader;
extern r134::Selection &meta;
extern samples::Index &idx;
struct Entry {
  uint32_t name, bytes;
  bool sf;
};
Entry entries[256];
char pool[9216];
unsigned minWave = ~0u;
unsigned count, poolUsed, over, sf, ds, wav, pack, folders, maxlen, deep, scanUs;
bool scanning;
const char *path(unsigned id) { return pool + entries[id].name; }
void step() {
  if (!scanning)
    return;
  using E = r134::Event;
  auto e = walker.step();
  unsigned n = strlen(walker.path);
  maxlen = std::max(maxlen, n);
  deep = std::max(deep, walker.depth);
  if (e == E::end || e == E::error) {
    scanning = false;
    scanUs = time_us_32() - scanUs;
  }
  if (e == E::folder)
    ++folders;
  if (e == E::other) {
    if (r134::suffix(walker.path, ".wav"))
      minWave = std::min<unsigned>(minWave, walker.entry.fsize);
    wav += r134::suffix(walker.path, ".wav");
    pack += r134::suffix(walker.path, ".dslibrary");
  }
  if (e == E::sf2 || e == E::dspreset) {
    sf += e == E::sf2;
    ds += e == E::dspreset;
    if (count >= std::size(entries) || poolUsed + n >= sizeof pool) {
      ++over;
      return;
    }
    entries[count++] = {poolUsed, uint32_t(walker.entry.fsize), e == E::sf2};
    strcpy(pool + poolUsed, walker.path);
    poolUsed += n + 1;
  }
}
void status() {
  say("SCAN mounted=%u busy=%u complete=%u err=%u skip=%u total=%u dirs=%u depth=%u longest=%u sf=%u "
      "ds=%u wav=%u packed=%u kept=%u over=%u pool=%u us=%u io=%lu sectors=%lu worst=%lu errors=%lu "
      "smallest=%u",
      disk::online, scanning, walker.complete, walker.result, walker.skipped, walker.seen, folders,
      deep, maxlen, sf, ds, wav, pack, count, over, poolUsed,
      scanning ? unsigned(time_us_32() - scanUs) : scanUs, disk::calls, disk::sectors, disk::worst,
      disk::errors, minWave);
}
bool command(const char *s) {
  unsigned i, j;
  if (!strcmp(s, "scan")) {
    if (!disk::drive && disk::mount()) {
      scanUs = time_us_32();
      scanning = walker.begin();
    }
    status();
  } else if (!strcmp(s, "state"))
    status();
  else if (numbers(s, "list", i)) {
    char tmp[404] = {};
    int len = 0;
    for (unsigned k = i; k < count && k < i + 24; ++k)
      len +=
          snprintf(tmp + len, sizeof(tmp) - len, " %c%lu", entries[k].sf ? 'S' : 'D', entries[k].bytes);
    say("FILES%s", tmp);
  } else if (numbers(s, "range", i, &j) && i <= j && j < 128) {
    reader.lo = i;
    reader.hi = j;
    say("RANGE %u %u", i, j);
  } else if (numbers(s, "inspect", i, &j) && i < count && disk::online) {
    auto t = time_us_32();
    auto e = reader.load(disk::files.io(), path(i), j, 1, meta);
    unsigned longest = 0, shortest = ~0u, loops = 0, low = 128, high = 0, stereo = 0;
    bool ok = e == r134::Error::ok && idx.open(meta.image, meta.bytes);
    if (ok)
      for (unsigned z = 0; z < meta.zones; ++z) {
        auto &r = idx.zones[z];
        unsigned ms = uint64_t(r.frames) * 1000 / r.rate;
        longest = std::max(longest, ms);
        shortest = std::min(shortest, ms);
        loops += !!r.loop;
        stereo += r.channels == 2;
        low = std::min<unsigned>(low, r.lo);
        high = std::max<unsigned>(high, r.hi);
      }
    say("META id=%u ord=%u ok=%u error=%u presets=%lu zones=%u min=%u max=%u loop=%u stereo=%u "
        "keys=%u-%u warnings=%u us=%lu",
        i, j, ok, unsigned(e), ok ? meta.info.count : 0ul, ok ? meta.zones : 0, shortest, longest,
        loops, stereo, low, high, meta.warnings, time_us_32() - t);
  } else if (numbers(s, "zone", i) && meta.bytes && idx.open(meta.image, meta.bytes) &&
             i < meta.zones) {
    auto &r = idx.zones[i];
    say("ZONE key=%u-%u vel=%u-%u root=%u rate=%lu frames=%lu bits=%u ch=%u loop=%u end=%lu trig=%u "
        "pos=%u len=%u",
        r.lo, r.hi, r.low, r.high, r.root, r.rate, r.frames, r.bits, r.channels, r.loop, r.end,
        r.trigger, r.position, r.length);
  } else
    return false;
  return true;
}
} // namespace lib
