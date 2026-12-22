#pragma once
#include "disk.hpp"
#include "drive.hpp"
#include "pico/sha256.h"
#include "public.h"
#include "traffic.hpp"

static_assert(FF_FS_READONLY);
static files::Store volume;
static files::File file;
static bool online, attempted, inject;
static unsigned served, bankReads, overlap, maxUS;
static uint64_t pending;
static unsigned sector;
alignas(4) static uint8_t sample[2048];
static unsigned cached = ~0u;
static bool equalSHA(const uint8_t *p, unsigned size, const uint8_t *expected) {
  pico_sha256_state_t state{};
  sha256_result_t sum;
  if (pico_sha256_try_start(&state, SHA256_BIG_ENDIAN, false) != PICO_OK)
    return false;
  pico_sha256_update(&state, p, size);
  pico_sha256_finish(&state, &sum);
  return !memcmp(sum.bytes, expected, 32);
}

template <class... Args> static void reply(const char *fmt, Args... args) {
  char line[384];
  snprintf(line, sizeof line, fmt, args...);
  tud_cdc_write_str(line);
  tud_cdc_write_char('\n');
  tud_cdc_write_flush();
}

static bool load(unsigned i) {
  cached = ~0u;
  if (i >= 32)
    return false;
  const unsigned offset = i * 2048;
  memset(sample, 0, sizeof sample);
  if (!volume.at(file, offset, sample, std::min(2048u, 64648u - offset)) ||
      !equalSHA(sample, sizeof sample, bankHashes + i * 32))
    return false;
  ++bankReads;
  if (traffic::count && traffic::active)
    ++overlap;
  cached = i;
  return true;
}
static bool verify() {
  for (unsigned i = 0; i < 32; ++i)
    if (!load(i))
      return false;
  cached = ~0u;
  return true;
}
static bool openBank() {
  if (!host() || !disk.start() || !volume.mount(disk) ||
      volume.fs.volbase != 32 || volume.fs.dirbase != 512 ||
      volume.fs.csize != 64 || !disk.get(32, sample, 1) ||
      files::u32(sample + 39) != 0xb470241c ||
      !volume.open(file, "miniMIDI/NIGHT8/BANK.BIN") || file.size() != 64648)
    return false;
  return verify();
}

extern "C" void tud_mount_cb() { pico_drive_mount(); }
extern "C" void tud_umount_cb() { r114::disconnect(); }
bool r121_ready() { return online && disk.same(); }
static bool queueRead(void *, uint64_t token, uint32_t lba) {
  if (pending || lba >= 32768)
    return false;
  pending = token;
  sector = lba;
  return true;
}
static void cancel(void *, uint64_t token) {
  if (token == pending)
    pending = 0;
}
static void bind_image() {
#ifdef CURATED
  constexpr bool sim = false;
#else
  constexpr bool sim = true;
#endif
  if (!r114::bind({32768, nullptr, queueRead, cancel, sim}))
    leave();
}
#ifndef CURATED
// Only the synthetic profile fetches host pages. The PC selects no paths.
alignas(4) static uint8_t page[16384];
static unsigned pageID = ~0u;
static bool pageIn(unsigned id) {
  if (pageID == id)
    return true;
  pageID = ~0u;
  reply("PAGE %u", id);
  unsigned start = time_us_32(), n = 0;
  while (n < sizeof page) {
    pump();
    if (aborting || lost || !pending || time_us_32() - start > 210000) {
      aborting = true;
      return false;
    }
    n += tud_cdc_read(page + n, sizeof page - n);
  }
  if (!equalSHA(page, sizeof page, pageHashes + 32 * id))
    return false;
  pageID = id;
  return true;
}
#include "take.hpp"
#endif
static const uint8_t *source(unsigned lba) {
  if (inject) {
    inject = false;
    return nullptr;
  }
#ifdef CURATED
  if (lba >= 96 && lba < 224) {
    unsigned i = (lba - 96) / 4;
    if (cached != i && !load(i)) {
      online = false;
      return nullptr;
    }
    return sample + 512 * (lba % 4);
  }
  static uint8_t scratch[512];
  memset(scratch, 0, 512);
  if (lba < 96) {
    for (unsigned i = 0; i < sizeof lbas; i++)
      if (lbas[i] == lba)
        return metadata + i * 512;
  } else {
    unsigned pos = 512 * (lba - 224);
    if (pos < sizeof documents)
      memcpy(scratch, documents + pos,
             std::min(512u, unsigned(sizeof documents) - pos));
  }
  return scratch;
#else
  return pageIn(lba / 32) ? page + 512 * (lba % 32) : nullptr;
#endif
}

static void status() {
  auto s = r114::stats();
  reply("STAT ready=%u midi=%u trees=%u events=%u held=%u pedal=%u pad=%u "
        "misses=%u bank=%u overlap=%u writes=%u flash=%u demo=%u errors=%u "
        "timeout=%u maxus=%u lost=%u sd_oe=%u audio_oe=%u",
        r121_ready(), traffic::idx != 255, configs, traffic::count,
        traffic::keys.held, traffic::keys.pedal, traffic::keys.pad,
        traffic::miss, bankReads, overlap, disk.sectorWrites, s.reads[0],
        s.reads[1], s.failures, s.timeouts, maxUS, lost, oe(10), oe(18));
}
static void serve() {
  char line[48]{};
  unsigned n = 0;
  started = ms();
  auto limit = make_timeout_time_ms(210000);
  while (!aborting && !time_reached(limit)) {
    if (attempted)
      pump();
    else {
      watchdog_update();
      tud_task_ext(0, false);
    }
    r114::poll(time_us_32());
    if (pending) {
      const auto token = pending;
      unsigned start = time_us_32();
      auto p = source(sector);
      maxUS = std::max(maxUS, unsigned(time_us_32() - start));
      r114::poll(time_us_32());
      if (pending == token) {
        pending = 0;
        r114::complete(token, p);
        ++served;
      }
    }
    if (!tud_cdc_available())
      continue;
    int c = tud_cdc_read_char();
    if (c != '\n') {
      if (c >= 32 && n < sizeof line - 1)
        line[n++] = char(c);
      continue;
    }
    line[n] = 0;
    n = 0;
    if (!strcmp(line, "id"))
      reply("LINK uid=%s build=R121 mhz=%u audio_oe=%u sd_oe=%u", uid,
            unsigned(clock_get_hz(clk_sys) / 1000000), oe(18), oe(10));
    else if (!strcmp(line, "enable") && !attempted) {
      attempted = true;
      online = openBank();
      traffic::active = online;
      status();
    } else if (!strcmp(line, "check") && r121_ready()) {
      online = verify();
      status();
    } else if (!strcmp(line, "stat"))
      status();
    else if (!strcmp(line, "fault")) {
      inject = true;
      reply("OK test");
    } else if (!strcasecmp(line, "panic")) {
      traffic::active = false;
      traffic::keys.release();
      status();
    }
#ifndef CURATED
    // Bravo clear starts its acknowledgement sequence at zero for every take.
    else if (!strcmp(line, "rearm") && r121_ready() && !traffic::keys.held &&
             !traffic::keys.pedal && !traffic::keys.pad && !traffic::miss) {
      traffic::count = 0;
      traffic::keys = {};
      traffic::active = true;
      status();
    } else if (!strncmp(line, "take ", 5))
      take(line + 5);
#endif
    else if (!strcasecmp(line, "bootsel"))
      leave(true);
    else if (!strcasecmp(line, "reboot"))
      break;
    else
      reply("ERR");
  }
  if (online && disk.same())
    volume.close(file);
  volume.detach();
}
