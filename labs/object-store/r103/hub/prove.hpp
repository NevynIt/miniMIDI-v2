#pragma once
#ifdef MODE_halo
#define HALO_ONLY 1
#endif
#define R103_READ_TIMING 1
#include "../preload.hpp"
#include "player.hpp"
static constexpr char action[] = "load";
static uint8_t pcm[11136 * 2];
static bool run() {
  if (cfgCRC != 0xe6f42f3a || tuh_msc_get_block_count(drive, 0) != 3915776)
    return false;
  static uint8_t serial[128]{};
  unsigned serialHash = 2166136261u;
  if (tuh_descriptor_get_serial_string_sync(drive, 0x409, serial, sizeof serial) !=
          XFER_RESULT_SUCCESS ||
      serial[0] < 4 || serial[0] > sizeof serial || serial[1] != 3)
    return false;
  for (unsigned i = 2; i < serial[0]; i += 2)
    serialHash = (serialHash ^ serial[i]) * 16777619u;
  if (serialHash != 0x0f5357ea)
    return false;
  auto &b = usb_bank::boot;
  auto start = time_us_32();
  auto service = []() {
    pump();
    if (lost || aborting)
      usb_bank::boot.detached(drive);
  };
  auto bank = b.load(drive, service, ms);
  auto end = time_us_32();
  say("LOAD bytes=%u crc=%08x result=%u start_to_bank_us=%u preload_us=%u reads=%u sectors=%u "
      "pages=%u worst_us=%u worst_page_us=%u arena_struct=%u",
      usb_bank::bytes, b.verifiedCRC(), unsigned(b.result), end - hostStartUs, end - start, b.reads,
      b.sectors, b.pages, b.maxReadUs, b.maxPageUs, unsigned(sizeof b));
  if (!bank || b.open || aborting || lost)
    return false;
  unsigned previous = b.reads;
  auto sample = bank->find(mmb1::halo);
  if (!sample || sample->frames != 5568 || sample->root != 72)
    return false;
  auto raw = mmb1::crc32(sample->pcm, sample->frames * 2);
  r99::Player player;
  player.bind(bank);
  if (!player.strike({1, 1}, 0, 9, 72, 127))
    return false;
  unsigned peak = 0, maxBlock = 0, nonzero = 0;
  for (unsigned i = 0; i < 11136; i += 48) {
    uint32_t tick = time_us_32();
    for (unsigned j = i; j < i + 48; j++) {
      int dry[8]{};
      player.mix(dry);
      auto v = dry[0];
      pcm[2 * j] = uint8_t(v);
      pcm[2 * j + 1] = uint8_t(unsigned(v) >> 8);
      peak = std::max(peak, unsigned(v < 0 ? -v : v));
      nonzero += v != 0;
    }
    maxBlock = std::max(maxBlock, unsigned(time_us_32() - tick));
    service();
    if (aborting)
      return false;
  }
  uint32_t crc = mmb1::crc32(pcm, sizeof pcm);
  player.panic();
  int dry[8]{};
  player.mix(dry);
  say("HALO key=72 vel=127 frames24=5568 crc24=%08x frames48=11136 crc48=%08x nonzero=%u peak=%u "
      "block_us=%u reads_during=%u panic=%d",
      raw, crc, nonzero, peak, maxBlock, b.reads - previous, dry[0]);
  return !player.active() && raw == 0x02e54042 && crc == 0x4ba09cca && nonzero && peak < 32768 &&
         previous == b.reads && !dry[0];
}
