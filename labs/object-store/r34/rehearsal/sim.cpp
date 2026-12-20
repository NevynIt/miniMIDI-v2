// Offline sparse FAT16 rehearsal. USB functions below are memory test doubles.
#include "ff.h"

#include "diskio.h"
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

std::map<unsigned, std::array<BYTE, 512>> disk;
static bool lost, matched, served;
static uint8_t drive = 1;
static unsigned sectors = 3915776, folder;
static FATFS fs;
static FIL file;
#include "../common.hpp"
static void say(const char *s, ...) {}
static bool tuh_msc_ready(int) { return true; }
static bool finish(bool b) { return b; }
static bool tuh_msc_test_unit_ready(int, int, int, int) { return true; }
static int complete;
extern "C" DSTATUS disk_status(BYTE d) { return d ? STA_NOINIT : 0; }
extern "C" DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
extern "C" DRESULT disk_read(BYTE d, BYTE *p, LBA_t pos, UINT n) {
  if (d || pos + n > sectors)
    return RES_ERROR;
  for (unsigned i = 0; i < n; ++i)
    memcpy(p + 512 * i, disk[pos + i].data(), 512);
  return RES_OK;
}
static bool tuh_msc_write10(int a, int lun, const BYTE *p, LBA_t pos, UINT n,
                            int, int) {
  assert(a == 1 && !lun && pos >= 34 && pos + n <= sectors);
  for (unsigned i = 0; i < n; ++i)
    memcpy(disk[pos + i].data(), p + 512 * i, 512);
  return true;
}
bool identify() {
  if (f_mount(&fs, "", 1))
    return false;
  FILINFO fi{};
  folder = f_stat("miniMIDI", &fi);
  matched = fs.n_fats == 2 && fs.fatbase == 34 && fs.fsize == 239 &&
            fs.dirbase == 512 && fs.database == 544 && fs.n_fatent == 61177;
  return matched;
}
#include "load.hpp"
static void put(uint8_t *p, unsigned num, unsigned n) {
  while (n--) {
    *p++ = num & 255;
    num >>= 8;
  }
}
static std::vector<char> src(unsigned v, const char *path) {
  std::ifstream f("kit/" + std::to_string(v) + "/" + path, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
int main(int argc, char **argv) {
  auto boot = disk[32].data();
  auto part = disk[0].data() + 446;
  put(disk[0].data() + 510, 0xaa55, 2);
  part[4] = 6;
  put(part + 8, 32, 4);
  put(part + 12, sectors - 32, 4);
  boot[0] = 0xeb;
  boot[1] = 0x3c;
  boot[2] = 0x90;
  put(boot + 11, 512, 2);
  boot[13] = 64;
  boot[14] = 2;
  boot[16] = 2;
  put(boot + 17, 512, 2);
  boot[21] = 248;
  boot[22] = 239;
  put(boot + 32, sectors - 32, 4);
  put(boot + 510, 0xaa55, 2);
  for (unsigned c = 0; c < 15168; c++)
    for (unsigned copy : {34, 273})
      put(disk[copy + c / 256].data() + (c % 256) * 2, c ? 65535 : 65528, 2);
  auto root = disk[512].data();
  bool exists = argc > 1 && std::string(argv[1]) == "exists";
  memcpy(root, exists ? "MINIMIDI   " : "OLD     TXT", 11);
  root[11] = exists ? 16 : 32;
  root[26] = 2;
  root[28] = 3;
  memcpy(disk[544].data(), "xyz", 3);
  auto orig = disk[512];
  auto prev = disk[544];
  bool disagree = argc > 1 && std::string(argv[1]) == "mirror";
  if (disagree)
    disk[273][17] ^= 1;
  action('V');
  if (disagree) {
    assert(!armed && !writes);
    puts("FAT mismatch rejected");
    return 0;
  }
  if (exists) {
    assert(!armed && !writes);
    puts("collision rejected");
    return 0;
  }
  assert(armed);
  for (unsigned i = 0; i < total; i++) {
    auto &k = kit[i];
    auto data = src(k.version, k.path);
    assert(data.size() >= k.size + k.offset);
    memcpy(stage, data.data() + k.offset, k.size);
    if (argc > 1 && i == 0)
      stage[10] ^= 1;
    action('W');
    if (argc > 1) {
      assert(failed && !writes);
      puts("CRC fail closed");
      return 0;
    }
    assert(!failed && next == i + 1);
    if (!armed) {
      assert(identify() && folder == FR_OK);
      for (auto path : {"START.HTM", "APC.HTM", "AFTER.MMS", "QUIET.LUA",
                        "GLASS.TXT", "MANIFEST.TXT"}) {
        auto f = std::string("miniMIDI/") + path;
        auto ref = src(k.version, f.c_str());
        assert(f_open(&file, f.c_str(), FA_READ) == FR_OK);
        assert(ref.size() == f_size(&file) && !ref.empty());
        std::vector<char> buf(ref.size());
        UINT got;
        assert(f_read(&file, buf.data(), buf.size(), &got) == FR_OK &&
               got == ref.size() && buf == ref);
        assert(f_close(&file) == FR_OK);
      }
      assert(!memcmp(orig.data(), root, 32) && prev == disk[544]);
      f_mount(nullptr, "", 0);
      printf("v%u exact, writes %u verified %u\n", k.version, writes,
             readsBack);
      if (next < total) {
        served = true;
        action('V');
        assert(armed);
      }
    }
  }
  action('U');
  assert(!failed);
}
