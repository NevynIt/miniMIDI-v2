#include "store.hpp"
#include "ff.h"
#include <cstring>
#include <initializer_list>

namespace r65 {
Session session;

uint32_t crc32(const uint8_t *bytes, unsigned size, uint32_t seed) {
  // Reflected CRC-32, also used by the R46 manifest and ZIP entries.
  constexpr uint32_t table[] = {0,          0x1db71064, 0x3b6e20c8, 0x26d930ac,
                                0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
                                0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c,
                                0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c};
  uint32_t n = ~seed;
  while (size--) {
    n ^= *bytes++;
    n = table[n & 15] ^ (n >> 4);
    n = table[n & 15] ^ (n >> 4);
  }
  return ~n;
}

bool valid_name(const char *s) {
  if (!s || !*s || *s == ' ')
    return false;
  unsigned n = 0;
  for (; s[n]; ++n) {
    char c = s[n];
    if (n >= MaxName ||
        !((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' '))
      return false;
  }
  if (s[n - 1] == ' ')
    return false;
  if (n == 3 && (!strcmp(s, "CON") || !strcmp(s, "PRN") || !strcmp(s, "AUX") ||
                 !strcmp(s, "NUL")))
    return false;
  if (n == 4 && s[3] >= '1' && s[3] <= '9' &&
      (!strncmp(s, "LPT", 3) || !strncmp(s, "COM", 3)))
    return false;
  return true;
}

namespace {
struct Asset {
  const char *path;
  unsigned length;
  uint32_t crc;
};
#include "catalog.hpp"
constexpr const char *inputs[] = {"musical", "pc", "keys", "aux"};
constexpr char Manifest[] = "manifest.json";
char json[4096];
uint8_t page[2048], sector[512];
FIL in, out;
bool full;

bool valid(Tone t) {
#ifdef R65_EXTENDED
  if (!validExtension(t))
    return false;
#endif
  return t.level <= 100 && t.first <= 1 && t.monitor < 4 && t.record < 4;
}

// Preserve every other R46 field verbatim. The generator bounds the template,
// and no name may contain a JSON escape character or a path separator.
unsigned render(const Saved &s) {
  char value[4] = {};
  auto n = s.tone.level;
  char *digit = value + 3;
  do {
    *--digit = '0' + n % 10;
    n /= 10;
  } while (n);
  const char *fields[] = {s.name,
                          digit,
                          s.tone.first ? "firstNote" : "play",
                          inputs[s.tone.monitor],
                          inputs[s.tone.record],
                          ""};
  json[0] = 0;
  for (unsigned i = 0; i < 6; i++) {
    strcat(json, parts[i]);
    strcat(json, fields[i]);
  }
  return strlen(json);
}

struct Path {
  char p[96] = "Sets/";
  explicit Path(const Saved &s, const char *tail = nullptr) {
    strcat(p, s.name);
    if (tail) {
      strcat(p, s.side() == 'A' ? "/A/" : "/B/");
      strcat(p, tail);
    }
  }
  const char *marker(const Saved &s) {
    strcat(p, s.side() == 'A' ? "/A.OK" : "/B.OK");
    return p;
  }
};

bool write_block(const void *src, unsigned len) {
  UINT put = 0;
  if (f_write(&out, src, len, &put) != FR_OK)
    return false;
  if (put != len)
    full = true;
  return put == len;
}

bool write_file(const char *path, const void *src, unsigned len,
                bool existing = false) {
  FRESULT r = f_open(
      &out, path, FA_WRITE | (existing ? FA_OPEN_EXISTING : FA_CREATE_ALWAYS));
  if (r == FR_DENIED)
    full = true;
  if (r != FR_OK)
    return false;
  bool ok = (!existing || f_size(&out) == len) && write_block(src, len);
  return f_close(&out) == FR_OK && ok;
}

bool read_block(void *dst, unsigned len) {
  UINT got = 0;
  return f_read(&in, dst, len, &got) == FR_OK && got == len;
}

bool mkdir_once(const char *path) {
  auto r = f_mkdir(path);
  if (r == FR_DENIED)
    full = true;
  return r == FR_OK || r == FR_EXIST;
}

// A single, bounded transfer buffer. Only compile-time R46 relative paths
// reach the filesystem. Check the source while copying and reopen the result.
bool baseTransfer(const Saved &from, const Saved *to) {
  unsigned length = render(from);
  if (f_open(&in, Path(from, Manifest).p, FA_READ) != FR_OK)
    return false;
  bool ok = f_size(&in) == length;
  for (unsigned pos = 0; ok && pos < length;) {
    unsigned n = length - pos;
    if (n > sizeof page)
      n = sizeof page;
    ok = read_block(page, n) && !memcmp(page, json + pos, n);
    pos += n;
  }
  if (f_close(&in) != FR_OK || !ok)
    return false;
  for (auto &file : files) {
    if (f_open(&in, Path(from, file.path).p, FA_READ) != FR_OK)
      return false;
    if (to) {
      auto r =
          f_open(&out, Path(*to, file.path).p, FA_WRITE | FA_CREATE_ALWAYS);
      if (r != FR_OK) {
        if (r == FR_DENIED)
          full = true;
        f_close(&in);
        return false;
      }
    }
    ok = f_size(&in) == file.length;
    uint32_t crc = 0;
    for (unsigned left = file.length; ok && left;) {
      unsigned n = left > sizeof page ? sizeof page : left;
      ok = read_block(page, n);
      if (ok)
        crc = crc32(page, n, crc);
      if (ok && to)
        ok = write_block(page, n);
      left -= n;
    }
    if (to && f_close(&out) != FR_OK)
      ok = false;
    if (f_close(&in) != FR_OK || !ok || crc != file.crc)
      return false;
  }
  if (!to)
    return true;
  length = render(*to);
  return write_file(Path(*to, Manifest).p, json, length);
}

bool transfer(const Saved &from, const Saved *to = nullptr) {
#ifdef R65_EXTENDED
  if ((to ? *to : from).tone.extension[0])
    return bundle(from, to, baseTransfer);
#endif
  return baseTransfer(from, to);
}

void put32(uint8_t *p, uint32_t v) {
  for (int i = 0; i < 4; i++)
    p[i] = v >> (8 * i);
}
uint32_t get32(const uint8_t *p) {
  uint32_t v = 0;
  for (int i = 3; i >= 0; i--)
    v = (v << 8) | p[i];
  return v;
}

const char *boot_path(const Saved &s) {
  return s.side() == 'A' ? "BOOT0.CFG" : "BOOT1.CFG";
}

// Two pre-sized sectors per choice. Only the inactive record is ever written.
// A boot record holds a logical name, never a copy of the active settings.
bool publish(const Saved &s, bool boot) {
  memset(sector, 0, sizeof sector);
  memcpy(sector, boot ? "B651" : "P651", 4);
  put32(sector + 4, s.generation);
  strcpy(reinterpret_cast<char *>(sector + 8), s.name);
  if (!boot) {
    sector[33] = s.tone.level;
    sector[34] = s.tone.first;
    sector[35] = s.tone.monitor;
    sector[36] = s.tone.record;
#ifdef R65_EXTENDED
    if (s.tone.extension[0]) {
      memcpy(sector + 37, "RS1", 3);
      memcpy(sector + 40, s.tone.extension, sizeof s.tone.extension);
    }
#endif
  }
  memcpy(sector + 504, "DONE", 4);
  put32(sector + 508, crc32(sector, 508));
  return write_file(boot ? boot_path(s) : Path(s).marker(s), sector, 512, true);
}

// Missing and torn records are not committed. Any actual I/O error blocks
// the transaction: never mistake an unreadable live revision for a free slot.
bool latest(Saved &chosen, const char *name = nullptr) {
  chosen = Saved{};
  for (unsigned side = 1; side <= 2; ++side) {
    Saved s;
    s.generation = side;
    if (name)
      strcpy(s.name, name);
    auto r = f_open(&in, name ? Path(s).marker(s) : boot_path(s), FA_READ);
    if (r == FR_NO_FILE || r == FR_NO_PATH)
      continue;
    if (r != FR_OK)
      return false;
    bool sized = f_size(&in) == 512;
    bool ok = !sized || read_block(sector, 512);
    if (f_close(&in) != FR_OK || !ok)
      return false;
    if (!sized || memcmp(sector, name ? "P651" : "B651", 4) ||
        memcmp(sector + 504, "DONE", 4) ||
        crc32(sector, 508) != get32(sector + 508))
      continue;
    s.generation = get32(sector + 4);
    if (!s.generation || (s.generation % 2) != (side % 2) || sector[32])
      return false;
    const char *label = reinterpret_cast<char *>(sector + 8);
    if (!valid_name(label) || (name && strcmp(label, name)))
      return false;
    strcpy(s.name, label);
    if (name)
      s.tone = {sector[33], sector[34], sector[35], sector[36]};
#ifdef R65_EXTENDED
    if (name && sector[37]) {
      if (memcmp(sector + 37, "RS1", 3) || !sector[40])
        return false;
      memcpy(s.tone.extension, sector + 40, sizeof s.tone.extension);
    }
#endif
    if (!valid(s.tone))
      return false;
    if (s.generation > chosen.generation)
      chosen = s;
  }
  return true;
}

bool current(const Saved &s) {
  Saved live;
  return s.generation && latest(live, s.name) &&
         s.generation == live.generation &&
         !memcmp(&live.tone, &s.tone, sizeof(Tone));
}

bool ready(const Saved &s) { return current(s) && transfer(s); }

bool prepare(const Saved &s) {
  if (!mkdir_once(Path(s).p))
    return false;
  memset(sector, 0, 512);
  if (!write_file(Path(s).marker(s), sector, 512))
    return false;
  for (auto folder : {"", "Keys", "Bells", "Kit", "Kit/Hits"}) {
    Path path(s, folder);
    if (!*folder)
      path.p[strlen(path.p) - 1] = 0;
    if (!mkdir_once(path.p))
      return false;
  }
  return true;
}

bool scan() {
  session.count = 0;
  DIR dir;
  FILINFO info;
  if (f_opendir(&dir, "Sets") != FR_OK)
    return false;
  FRESULT r;
  while ((r = f_readdir(&dir, &info)) == FR_OK && info.fname[0]) {
    if (!(info.fattrib & AM_DIR) || !valid_name(info.fname))
      continue;
    Saved s;
    if (!latest(s, info.fname)) {
      r = FR_DISK_ERR;
      break;
    }
    if (s.generation && session.count < Limit)
      session.entries[session.count++] = s;
  }
  return f_closedir(&dir) == FR_OK && r == FR_OK && latest(session.boot);
}
} // namespace

void cancel() { session.pending = Saved{}; }

#ifdef R65_EXTENDED
bool inspect(const char *name, Saved &s) {
  return session.mounted && valid_name(name) && latest(s, name) && s.generation;
}
bool verified(const Saved &s) { return session.mounted && ready(s); }
#endif

void detach() {
  cancel();
  session.mounted = session.writable = false;
  session.count = 0;
  session.volume = 0;
  session.boot = Saved{};
}

Result attach(uint32_t volume, bool startup, bool allowWrites) {
  if (startup)
    session = Session{};
  detach();
  if (!volume)
    return Result::Missing;
  if (!scan()) {
    detach();
    return Result::Invalid;
  }
  session.mounted = true;
  session.writable = allowWrites;
  session.volume = volume;
  if (!startup)
    return Result::Ok; // late card: offer, never auto-load
  if (!session.boot.generation)
    return Result::BuiltIn;
  return load(session.boot.name);
}

Result load(const char *name, bool discard) {
  cancel();
  if (!session.mounted)
    return Result::Missing;
  if (session.dirty && !discard)
    return Result::Dirty;
  if (!valid_name(name))
    return Result::Name;
  Saved s;
  if (!latest(s, name) || !s.generation || !transfer(s))
    return Result::Invalid;
  session.source = s;
  session.sourceVolume = session.volume;
  session.edit = s.tone;
  session.dirty = session.playing = session.armed = false;
  return Result::Ok;
}

Result edit(Tone t) {
  cancel();
  if (!valid(t) || !session.source.generation)
    return Result::Invalid;
  session.edit = t;
  session.dirty = memcmp(&t, &session.source.tone, sizeof t) != 0;
  return Result::Ok;
}

Result preview(const char *name) {
  cancel();
  if (!session.mounted)
    return Result::Missing;
  if (!session.writable)
    return Result::ReadOnly;
  if (!valid_name(name))
    return Result::Name;
  if (!session.source.generation || session.volume != session.sourceVolume)
    return Result::Stale;
  Saved s;
  if (!latest(s, name))
    return Result::Invalid;
  if (!s.generation) {
    if (session.count == Limit)
      return Result::Full;
    strcpy(s.name, name);
  }
  session.pending = s;
  return s.generation ? Result::Replace : Result::New;
}

Result confirm(bool overwrite) {
  if (!session.mounted)
    return Result::Missing;
  if (!session.writable)
    return Result::ReadOnly;
  Saved s = session.pending;
  cancel();
  if (!s.name[0] || overwrite != (s.generation != 0))
    return Result::Confirm;
  Saved dest;
  if (session.volume != session.sourceVolume || !latest(dest, s.name) ||
      s.generation != dest.generation || !current(session.source))
    return Result::Stale;
  if (s.generation == UINT32_MAX || (s.generation && !transfer(dest)) ||
      !transfer(session.source))
    return Result::Invalid;
  full = false;
  ++s.generation;
  s.tone = session.edit;
  if (!prepare(s) || !transfer(session.source, &s) || !transfer(s))
    return full ? Result::Full : Result::Failed;
  if (!publish(s, false) || !ready(s) || !scan())
    return Result::Uncertain;
  session.source = s;
  session.dirty = false;
  return Result::Ok;
}

Result choose_boot(const char *name) {
  cancel();
  if (!session.mounted)
    return Result::Missing;
  if (!session.writable)
    return Result::ReadOnly;
  if (!valid_name(name))
    return Result::Name;
  Saved choice, marked;
  if (!latest(choice, name) || !choice.generation || !transfer(choice) ||
      !latest(marked) || marked.generation == UINT32_MAX)
    return Result::Invalid;
  strcpy(marked.name, name);
  ++marked.generation;
  if (!publish(marked, true) || !latest(session.boot) ||
      session.boot.generation != marked.generation ||
      strcmp(session.boot.name, name))
    return Result::Uncertain;
  return Result::Ok;
}

#ifdef R65_SEED
bool provision() {
  Saved s;
  strcpy(s.name, "NIGHT 8");
  s.generation = 1;
  memset(sector, 0, 512);
  return write_file("BOOT0.CFG", sector, 512) &&
         write_file("BOOT1.CFG", sector, 512) &&
         write_file(Path(s).marker(s), sector, 512) && transfer(s) &&
         publish(s, false);
}
#endif
} // namespace r65
