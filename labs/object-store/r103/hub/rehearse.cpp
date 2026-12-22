// Memory-only transport with the observed FAT16 geometry and synthetic files.
#include <cstdint>
#include <cstdio>
#include <cassert>
#include <cstring>
#include <algorithm>
#include <map>
#include <array>
#include "mmb1.hpp"
static uint8_t drive = 1;
static bool lost, aborting;
static unsigned cfgCRC = 0xe6f42f3a;
static unsigned ms() { return 0; }
static unsigned time_us_32() { return 0; }
static void pump() { assert(false); }
template <class... Args> void say(const char *fmt, Args... args) {
  printf(fmt, args...);
  puts("");
}
static std::map<unsigned, std::array<uint8_t, 512>> media;
struct status_t {
  unsigned signature = 0, tag = 0, status = 0, data_residue = 0;
} status;
struct tuh_msc_complete_data_t {
  status_t *cbw = &status, *csw = &status;
};
static constexpr int MSC_CSW_SIGNATURE = 0, XFER_RESULT_SUCCESS = 0;
struct tusb_desc_device_t {
  unsigned iSerialNumber = 0, bcdDevice = 0x100;
};
static bool tuh_descriptor_get_device_local(int, tusb_desc_device_t *) { return true; }
static int tuh_descriptor_get_serial_string_sync(int, int, uint8_t *, unsigned) { return 1; }
static unsigned tuh_msc_get_block_count(int, int) { return 3915776; }
static bool tuh_msc_ready(int) { return true; }
static bool tuh_msc_mounted(int) { return true; }
static unsigned inject;
using Callback = bool (*)(uint8_t, const tuh_msc_complete_data_t *);
static bool tuh_msc_test_unit_ready(int, int, Callback cb, int) {
  tuh_msc_complete_data_t result;
  return cb(drive, &result);
}
static bool tuh_msc_read10(int, int, uint8_t *d, unsigned l, unsigned n, Callback cb, int) {
  for (unsigned i = 0; i < n; ++i)
    memcpy(d + 512 * i, media[l + i].data(), 512);
  return tuh_msc_test_unit_ready(1, 0, cb, 0);
}
static bool tuh_msc_write10(int, int, const uint8_t *d, unsigned l, unsigned n, Callback cb, int) {
  if (inject && !--inject) {
    aborting = true;
    return false;
  }
  for (unsigned i = 0; i < n; ++i)
    memcpy(media[l + i].data(), d + 512 * i, 512);
  return tuh_msc_test_unit_ready(1, 0, cb, 0);
}
#include "inspect.hpp"
static void le(uint8_t *p, unsigned v, unsigned n = 2) {
  for (unsigned i = 0; i < n; i++, v >>= 8)
    p[i] = v;
}
static void entry(unsigned lba, unsigned i, const char *name, unsigned cl, bool folder = true) {
  auto p = media[lba].data() + 32 * i;
  memcpy(p, name, 11);
  p[11] = folder ? 16 : 32;
  le(p + 26, cl);
  if (!folder)
    le(p + 28, 512);
}
int main(int argc, char **argv) {
  unsigned test = argc > 1 ? unsigned(argv[1][0] - '0') : 0;
  auto m = media[0].data(), b = media[32].data();
  m[450] = 6;
  le(m + 454, 32, 4);
  le(m + 458, 3915776 - 32, 4);
  le(m + 510, 0xaa55);
  b[0] = 0xeb;
  b[1] = 0x3c;
  b[2] = 0x90;
  le(b + 11, 512);
  b[13] = 64;
  le(b + 14, 2);
  b[16] = 2;
  le(b + 17, 512);
  b[21] = 248;
  le(b + 22, 239);
  le(b + 28, 32, 4);
  le(b + 32, 3915776 - 32, 4);
  b[38] = 41;
  le(b + 39, 0xb470241c, 4);
  memcpy(b + 54, "FAT16   ", 8);
  le(b + 510, 0xaa55);
  for (unsigned base : {34, 273})
    for (unsigned c = 0; c < 61177; c++) {
      unsigned v = c == 0 ? 0xfff8 : c < 54857 ? 0xffff : 0;
      le(media[base + c / 256].data() + 2 * (c % 256), v);
    }
  entry(512, 0, "MINIMIDI   ", 2);
  entry(544, 0, ".          ", 2);
  entry(544, 1, "..         ", 0);
  entry(544, 2, "OLD     WAV", 3, false);
  media[608].fill(42);
  if (test == 1)
    entry(544, 3, "NIGHT8     ", 4);
  if (test == 2)
    media[280][42] ^= 1;
  serialHash = test == 3 ? 123 : 0x0f5357ea;
  if (test == 4)
    inject = 90;
  if (test == 5)
    cfgCRC = 0;
  auto before = media;
  bool ok = run();
  assert(ok == (test == 0));
  if (test && test != 4)
    assert(!writeCount);
  for (auto &[lba, data] : before) {
    if (lba == 544)
      assert(!memcmp(data.data(), media[lba].data(), 96));
    else if (lba < 34 || lba >= 512 || test == 1 || test == 2 || test == 3 || test == 5)
      assert(data == media[lba]);
  }
  if (!test) {
    enabled = true;
    assert(!permitted(tmp, 608, 1) && !permitted(tmp, 0, 1) && !permitted(tmp, 544, 1));
    memcpy(tmp, media[34].data(), 512);
    tmp[6] = 0;
    assert(!permitted(tmp, 34, 1));
  }
}
