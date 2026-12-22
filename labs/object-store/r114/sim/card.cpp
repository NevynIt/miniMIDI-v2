#include "sd_reader.hpp"
#include "tusb.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

// The only media in this executable are bytes from the disposable image.
// Replay SPI replies, including an independently calculated CRC and delay.
namespace {
struct Card {
  std::vector<uint8_t> disk;
  unsigned offset{}, current{}, reads{}, ticks{}, maxTicks{}, wait{};
  uint8_t msg[6]{};
  uint16_t crc{};
  bool selected{}, corrupt{}, missing{};
  void select(bool state) {
    selected = state;
    offset = 0;
  }
  uint8_t exchange(uint8_t value) {
    ++ticks;
    if (!selected) {
      assert(value == 255);
      return 255;
    }
    unsigned i = offset++;
    if (i == 0) {
      assert(value == 255);
      return 255;
    }
    if (i <= 6) {
      msg[i - 1] = value;
      return 255;
    }
    assert(value == 255);
    if (i == 7) {
      assert(msg[0] == 0x51);
      current = 0;
      unsigned c = 0;
      for (unsigned k = 0; k < 5; k++) {
        if (k)
          current = (current << 8) | msg[k];
        for (int bit = 7; bit >= 0; --bit) {
          bool feedback = ((c >> 6) ^ (msg[k] >> bit)) & 1;
          c = ((c << 1) & 127) ^ (feedback ? 9 : 0);
        }
      }
      assert(msg[5] == (c * 2 + 1));
      assert(current < 832);
      ++reads;
    }
    if (missing)
      return 255;
    if (i == 7)
      return 0;
    if (i < 8 + wait)
      return 255;
    if (i == 8 + wait) {
      crc = 0;
      return 0xfe;
    }
    i -= 9 + wait;
    if (i < 512) {
      auto byte = disk[512 * current + i];
      unsigned x = (crc >> 8) ^ byte;
      x ^= x >> 4;
      crc = uint16_t((crc << 8) ^ (x << 12) ^ (x << 5) ^ x);
      return byte;
    }
    assert(i <= 513);
    return i == 512 ? crc >> 8 : uint8_t(crc) ^ corrupt;
  }
};
int32_t result;
} // namespace
extern "C" bool tud_msc_async_io_done(int32_t n, bool isr) {
  assert(!isr);
  result = n;
  return true;
}
extern "C" bool tud_msc_set_sense(uint8_t, uint8_t, uint8_t, uint8_t) {
  return true;
}

int main() {
  std::ifstream f("simcard.img", std::ios::binary);
  Card c;
  c.disk.assign(std::istreambuf_iterator<char>(f), {});
  assert(c.disk.size() == 832 * 512);
  r114::SdReader<Card> reader(c);
  assert(r114::bind(reader.reader(832)));
  pico_drive_mount();
  uint8_t out[512]{};
  auto read = [&](unsigned pos) {
    result = 0;
    assert(tud_msc_read10_cb(1, pos, 0, out, sizeof out) == TUD_MSC_RET_ASYNC);
    for (unsigned t = 0; t <= r114::timeout_us && !result; t += 100) {
      c.ticks = 0;
      r114::poll(t);
      reader.step();
      if (c.maxTicks < c.ticks)
        c.maxTicks = c.ticks;
      assert(c.ticks <= 33);
    }
    assert(result && !c.selected);
  };
  for (unsigned i = 0; i < 832; i++) {
    c.wait = i % 127;
    unsigned lba = i * 71 % 832;
    read(lba);
    assert(result == 512 && c.current == lba &&
           !memcmp(out, c.disk.data() + 512 * lba, 512));
  }
  c.corrupt = true;
  read(5);
  assert(result == TUD_MSC_RET_ERROR);
  c.corrupt = false;
  c.wait = 1000000;
  read(6);
  assert(result == TUD_MSC_RET_ERROR && r114::stats().timeouts == 1);
  c.wait = 0;
  read(7);
  assert(result == 512);
  c.missing = true;
  read(8);
  assert(result == TUD_MSC_RET_ERROR && !tud_msc_test_unit_ready_cb(1));
  assert(tud_msc_test_unit_ready_cb(0));
  printf("CMD17 model, 832 exact sectors, bad CRC, timeout, retry and no "
         "response passed, max %u bytes per poll\n",
         c.maxTicks);
}
