#pragma once
// Keep independent FAT cursors per mapped file for this immutable mount.
// Opening paths and checking timestamps belongs to preload, never to a note.
struct Cursors {
  FIL files[r134::Files]{};
  bool opened[r134::Files]{};
  r134::Selection *source = nullptr;
  // Three independent forward read-ahead windows, never beyond a zone.
  struct Line {
    alignas(4) uint8_t bytes[4608];
    unsigned file, offset, size, used;
  } lines[3];
  unsigned recent = 0;
  bool streaming = false;
  samples::Player *player = nullptr;
  void close() {
    for (unsigned i = 0; i < r134::Files; i++)
      if (opened[i]) {
        f_close(files + i);
        opened[i] = false;
      }
  }
  static bool read(void *ctx, const char *path, r134::Stamp stamp, uint32_t offset, uint8_t *data,
                   unsigned n) {
    auto &self = *static_cast<Cursors *>(ctx);
    auto &s = *self.source;
    if (!disk::online || !s.bytes)
      return false;
    unsigned i = 0;
    while (i < s.header().files && path != s.name(i))
      ++i;
    if (i >= s.header().files || i >= r134::Files || !(stamp == s.files[i]))
      return false;
    auto &file = self.files[i];
    if (!self.opened[i]) {
      r134::Stamp found{};
      if (!r134::Fat::stat(&disk::files, path, found) || !(stamp == found) ||
          f_open(&file, path, FA_READ) != FR_OK)
        return false;
      self.opened[i] = true;
    }
    UINT actual;
    if (self.streaming && !(offset % 512) && !(n % 512)) {
      for (unsigned j = 0; j < 3; j++) {
        auto &l = self.lines[j];
        if (l.size && l.file == i && offset >= l.offset && offset - l.offset + n <= l.size) {
          l.used = ++self.recent;
          memcpy(data, l.bytes + (offset - l.offset), n);
          return true;
        }
      }
    }
    if (self.streaming) {
      // The first page may start inside a sector. Align the read down and
      // include the next whole page to avoid separate head and tail reads.
      auto *old = &self.lines[0];
      for (auto &line : self.lines)
        if (!line.size || line.used < old->used)
          old = &line;
      auto &l = *old;
      for (unsigned j = 0; j < s.zones; j++) {
        auto &z = self.player->index.zones[j];
        unsigned base = offset - offset % 512, lead = offset - base;
        if (z.file != i || base < z.offset || base - z.offset >= z.stride() * z.frames)
          continue;
        unsigned avail = z.frames * z.stride() - (base - z.offset);
        unsigned size = z.stride() == 6 ? sizeof l.bytes : 4096;
        if (lead)
          size = ((lead + n + 511) & ~511u) + 1536;
        else if (z.stride() == 6 && offset - z.offset < 12288)
          size = 3072;
        if (avail < size || size > sizeof l.bytes || size < lead + n)
          continue;
        l.size = 0;
        if ((f_tell(&file) != base && (f_lseek(&file, base) != FR_OK || f_tell(&file) != base)) ||
            f_read(&file, l.bytes, size, &actual) != FR_OK || actual != size || !disk::online)
          return false;
        l.file = i;
        l.offset = base;
        l.size = actual;
        l.used = ++self.recent;
        memcpy(data, l.bytes + lead, n);
        return true;
      }
    }
    if (f_size(&file) != stamp.size || offset > stamp.size || n > stamp.size - offset ||
        (f_tell(&file) != offset && (f_lseek(&file, offset) != FR_OK || f_tell(&file) != offset)))
      return false;
    return f_read(&file, data, n, &actual) == FR_OK && actual == n && disk::online;
  }
  static bool alive(void *, uint32_t id) { return disk::files.io().current(id); }
  static bool stat(void *, const char *name, r134::Stamp &stamp) {
    return r134::Fat::stat(&disk::files, name, stamp);
  }
  r134::IO io() { return {this, stat, nullptr, alive, read}; }
  r134::Error load(r134::Slot &slot, const char *name, unsigned ord, unsigned gen) {
    close();
    streaming = false;
    player = &slot.player;
    for (auto &line : lines)
      line.size = 0;
    slot.ready = false;
    source = &slot.s;
    auto e = lib::reader.load(disk::files.io(), name, ord, gen, *source);
    if (e == r134::Error::ok)
      e = r134::prime(io(), *source, slot.player, source->zones <= 4 ? R12_PAGES / 2 : std::min(10, R12_PAGES / 3));
    slot.player.lookahead = source->zones <= 4 ? 18 : 8;
    slot.player.headroom = 1;
    streaming = slot.ready = e == r134::Error::ok;
    return e;
  }
};
