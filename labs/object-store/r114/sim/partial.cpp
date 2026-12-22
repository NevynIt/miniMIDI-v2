// Direct application callback test. Unlike the BOT test, also supply offsets
// a 512 B endpoint buffer rarely sees. Model the async completion sink here.
#include "disk.hpp"
#include "simulated.hpp"
#include "tusb.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

static int32_t finished;
extern "C" bool tud_msc_async_io_done(int32_t n, bool isr) {
  assert(!isr);
  finished = n;
  return true;
}
extern "C" bool tud_msc_set_sense(uint8_t, uint8_t, uint8_t, uint8_t) {
  return true;
}

int main() {
  assert(!r114::bind({}));
  assert(r114::bind(r114::sim::reader()));
  pico_drive_mount();
  for (uint8_t lun : {0, 1}) {
    std::ifstream f(lun ? "simcard.img" : "drive_image.img", std::ios::binary);
    std::vector<uint8_t> disk(std::istreambuf_iterator<char>(f), {});
    assert(disk.size() == (lun ? 832u : 768u) * 512u);
    uint8_t out[514];
    for (unsigned lba = 0; lba < disk.size() / 512; lba++) {
      unsigned cut = 1 + (lba * 199) % 511;
      std::memset(out, 0x33, sizeof out);
      for (unsigned offset : {0u, cut}) {
        uint32_t n = offset ? 512 - cut : cut;
        int32_t got = tud_msc_read10_cb(lun, lba, offset, out + offset + 1, n);
        if (lun) {
          assert(got == TUD_MSC_RET_ASYNC);
          finished = 0;
          r114::sim::step(100);
          assert(finished == 0);
          r114::sim::step(7100);
          got = finished;
        }
        assert(got == int32_t(n) && out[0] == 0x33 && out[513] == 0x33);
        if (!offset)
          assert(out[cut + 1] == 0x33);
      }
      assert(!memcmp(out + 1, disk.data() + 512 * lba, 512));
    }
    assert(tud_msc_read10_cb(lun, 0, UINT32_MAX, out, 1) < 0);
    assert(tud_msc_read10_cb(lun, 0, 511, out, 2) < 0);
    assert(tud_msc_read10_cb(lun, 0, 1, out, UINT32_MAX) < 0);
    assert(tud_msc_read10_cb(lun, 0, 0, nullptr, 1) < 0);
    assert(tud_msc_read10_cb(lun, 0, 0, out, 0) < 0);
    assert(tud_msc_write10_cb(lun, 0, 11, out, 33) < 0);
    assert(tud_msc_read10_cb(lun, UINT32_MAX, 0, out, 1) < 0);
  }
  puts("Direct split callbacks 3200/3200, guards intact, invalid slices and "
       "partial writes rejected");
}
