// Core 0 owns the sampler and USB. Core 1 reads one page at a time.
#include "audio.hpp"
#include "card.hpp"
#include "pico/multicore.h"
#include "pico/stdio_usb.h"
#include "pico/unique_id.h"
#include "score.hpp"
#include "sd.hpp"
#include "tusb.h"
#if PREPARE
#include "authorization.h"
#endif
namespace {
files::PiZero disk;
files::Store vol;
r142::Card job;
r134::Reader reader;
r134::Slot slot;
r134::Stage stage;
files::Sampler streams[5];
files::Browser browser;
uint8_t page[r134::Chunk];
bool busy, cancelled, verified, running, scripted, armed;
unsigned expiry, nextBlock, lastPoll, longestGap, program, requested = 99;
constexpr unsigned idleLimit = 120000000;
unsigned now() { return time_us_32(); }
extern "C" uint32_t __StackTop[], __StackBottom[];
constexpr unsigned paint = 0xa537cd62;
void markStack() {
  uintptr_t sp;
  asm volatile("mov %0, sp" : "=r"(sp));
  for (volatile uint32_t *p = __StackBottom + 16; uintptr_t(p) + 128 < sp; ++p)
    *p = paint;
}
unsigned stackUsed() {
  volatile uint32_t *p = __StackBottom + 16;
  while (p < __StackTop && *p == paint)
    ++p;
  return uintptr_t(__StackTop) - uintptr_t(p);
}
struct Run {
  unsigned mode, keys, ms, attacks, offs, ioUs, late, peak, renderUs, maxRender,
      elapsed, preload, files, positions;
  unsigned fetches, bytes, worst, readStart, firstMiss, firstLate, start,
      cursors, requestUs, checkedMs, silentBlocks;
  uint32_t crc = ~0u;
} run;
uint16_t latency[4096];
auto &player = slot.player;
void render() {
  if (!running)
    return;
  unsigned t = now();
  if (int32_t(t - nextBlock) < 0)
    return;
  if (scripted)
    r142::tick(stage, run.ms, r142::Pattern(run.mode), run.keys);
  int16_t l[48], r[48], mix[96];
  stage.render48(l, r);
  unsigned level = 0;
  for (unsigned i = 0; i < 48; ++i) {
    mix[2 * i] = l[i];
    mix[2 * i + 1] = r[i];
    level = std::max(
        level, unsigned(std::max(std::abs(int(l[i])), std::abs(int(r[i])))));
  }
  run.peak = std::max(level, run.peak);
  if (!level && player.active())
    ++run.silentBlocks;
  run.crc =
      samples::update(run.crc, reinterpret_cast<uint8_t *>(mix), sizeof mix);
  if (player.stats.starved && !run.firstMiss)
    run.firstMiss = run.ms + 1;
  if (player.active() > run.positions) {
    unsigned mask = 0;
    for (auto &voice : player.voices)
      if (voice.z)
        mask |= 1u << voice.z->file;
    run.files = std::max(run.files, unsigned(__builtin_popcount(mask)));
    run.positions = player.active();
  }
  // The score uses unique notes and one layer per note. Count concurrent
  // voices beyond their pinned start, independently of underlying file count.
  unsigned streaming = 0;
  for (auto &voice : player.voices)
    if (voice.z &&
        voice.pos >= player.cache.starts[voice.z - player.index.zones].limit)
      ++streaming;
  run.cursors = std::max(run.cursors, streaming);
  unsigned end = now(), spent = end - t;
  run.renderUs += spent;
  run.maxRender = std::max(run.maxRender, spent);
  nextBlock += 1000;
  if (int32_t(end - nextBlock) > 0) {
    if (!run.late++)
      run.firstLate = run.ms + 1;
  }
  ++run.ms;
  if (scripted && run.ms == r142::durationMs)
    running = false;
}
#if PREPARE
files::BankShield guard;
bool saving, checked, attempted;
unsigned progress, nextUpdate;
#endif
extern "C" bool save_poll() {
  if (get_core_num())
    return true;
  watchdog_update();
  unsigned t = now();
  longestGap = std::max(longestGap, t - lastPoll);
  lastPoll = t;
  tud_task_ext(0, false);
  if (busy && tud_cdc_available()) {
    uint8_t c;
    if (tud_cdc_read(&c, 1) == 1)
      cancelled = true;
  }
  if (!stdio_usb_connected() || int32_t(t - expiry) >= 0)
    cancelled = true;
#if PREPARE
  if (saving) {
    if (tud_midi_available())
      cancelled = true;
    if (int32_t(t - nextUpdate) >= 0 && tud_cdc_write_available() >= 96) {
      char buf[96];
      int n = snprintf(buf, sizeof buf,
                       "PROGRESS index=%u read=%u written=%u gap=%u\n",
                       job.index, job.readBytes, job.sentBytes, longestGap);
      tud_cdc_write(buf, n);
      tud_cdc_write_flush();
      ++progress;
      nextUpdate = t + 1000000;
    }
  }
#endif
  render();
  return !cancelled;
}
void drain();
void quiet() {
  drain();
  running = armed = scripted = false;
  requested = 99;
  stage.panic();
  stage = {};
  for (auto &s : streams)
    s.close();
}
void finish() {
  quiet();
  vol.detach();
  disk.stop();
  verified = false;
#if PREPARE
  checked = false;
#endif
}
void begin() {
  busy = true;
  cancelled = false;
  lastPoll = now();
  longestGap = 0;
  expiry = lastPoll + idleLimit;
}
bool mount() {
  finish();
  begin();
  return disk.start() && disk.same() && vol.mount(disk);
}
bool verify() {
  return !vol.writing && !disk.writable() && job.source(vol) &&
         job.verify(vol, BANK_ID) && disk.same();
}
#if PREPARE
bool target() {
  char id[17];
  pico_get_unique_board_id_string(id, sizeof id);
  return !strcmp(id, TARGET_UID) && disk.crcCID == TARGET_CID &&
         disk.capacity == TARGET_SECTORS && disk.same();
}
void preview(char *out, size_t cap) {
  bool ok = mount() && target() && job.source(vol) && job.pathFor(BANK_ID) &&
            !strcmp(job.path, BANK_DIR) && !attempted &&
            guard.audit(vol, true) && guard.volid == TARGET_VOLUME &&
            guard.free == TARGET_FREE && guard.hint == guard.free &&
            guard.csize == 32 && guard.length == 15117 && guard.data == 34816 &&
            guard.clean && guard.need == 207 && target();
  vol.detach();
  checked = ok;
  snprintf(out, cap,
           "TIDE ok=%u keys=36-90 roots=60,66,72,78,84 files=%u bytes=%u "
           "reserved=%u free=%u fresh=%u stack=%u\n",
           ok, r142::fileCount, r142::estimate(),
           guard.need * guard.csize * 512, guard.free, !!guard.root,
           stackUsed());
  if (!ok)
    finish();
}
void prepare(char *out, size_t cap) {
  bool ok = !attempted && checked && !armed && !vol.dev && target() &&
            !tud_midi_available() && sd_protect_commands() && target();
  attempted = true;
  checked = false;
  unsigned start = now();
  lastPoll = start;
  longestGap = 0;
  nextUpdate = start;
  if (ok) {
    saving = true;
    disk.fence = &guard;
    ok = vol.mount(disk, true) && guard.reserve(vol) &&
         job.prepare(vol, BANK_ID) && !vol.handles && guard.added &&
         disk.flush();
    vol.detach();
    disk.fence = nullptr;
    saving = false;
  }
  unsigned end = now(), gap = longestGap, count = job.index;
  // No further write calls, including on failure. Reopen through a new read
  // session.
  bool reopened = disk.start() && target() && vol.mount(disk);
  verified = ok && reopened && verify();
  unsigned verifiedAt = now();
  bool healthy = verified && guard.audit(vol, false) &&
                 guard.free == TARGET_FREE - 207 && guard.free == guard.hint;
  snprintf(out, cap,
           "BANK ok=%u saved=%u files=%u syncs=%u read=%u written=%u "
           "prepare_us=%u verify_us=%u audit_us=%u progress=%u gap=%u stack=%u "
           "scratch=%u card=%u fence=%u err=%u\n",
           healthy, ok, count, unsigned(disk.flushes), job.readBytes,
           job.sentBytes, end - start, verifiedAt - end, now() - verifiedAt,
           progress, gap, stackUsed(), unsigned(sizeof job.work),
           unsigned(sizeof job), unsigned(sizeof guard), unsigned(vol.err));
  finish();
}
#endif
// Browse locally. Private paths never enter the serial protocol. A loose WAV
// gets an in-memory one-zone Decent Sampler map, with no sidecar on disk.
char library[3][r134::Path];
constexpr char alias[] = "Loose.dspreset";
constexpr char xml[] =
    "<DecentSampler><groups volume=\"-6dB\" attack=\"0.003\" "
    "release=\"0.070\"><group><sample path=\"Loose.WAV\" "
    "rootNote=\"60\"/></group></groups></DecentSampler>";
bool looseStat(void *, const char *p, r134::Stamp &s) {
  if (!strcmp(p, alias)) {
    s = {sizeof xml - 1, vol.epoch};
    return true;
  }
  return !strcmp(p, "Loose.WAV") && vol.stat(library[2], s);
}
bool looseRead(void *, const char *p, uint32_t off, uint8_t *d, unsigned n) {
  if (!strcmp(p, alias)) {
    if (off >= sizeof xml || n > sizeof xml - 1 - off)
      return false;
    memcpy(d, xml + off, n);
    return true;
  }
  return !strcmp(p, "Loose.WAV") &&
         streams[0].pull(library[2], nullptr, off, d, n);
}
// Keep the checked WAV handle, just as a regular preset does. Re-stat on
// every open or epoch change, never twice per refill through a deep path.
bool looseBound(void *ctx, const char *path, r134::Stamp stamp, uint32_t offset,
                uint8_t *dst, unsigned n) {
  if (!strcmp(path, alias))
    return stamp == r134::Stamp{sizeof xml - 1, vol.epoch} &&
           looseRead(ctx, path, offset, dst, n);
  return !strcmp(path, "Loose.WAV") &&
         streams[0].pull(library[2], &stamp, offset, dst, n);
}
r134::IO source(unsigned patch) {
  if (patch == 8)
    return {nullptr, looseStat, looseRead, nullptr, looseBound};
  return streams[0].io();
}
void browse(char *out, size_t cap) {
  quiet();
  memset(library, 0, sizeof library);
  bool ok = vol.browse(browser);
  unsigned counts[3]{}, attempts[3]{}, steps = 0;
  bool complete = false;
  while (ok && steps++ < 50000) {
    r134::Event event;
    if (!vol.next(browser, event, true) || !disk.poll()) {
      ok = false;
      break;
    }
    if (event == r134::Event::end) {
      complete = true;
      break;
    }
    auto *p = browser.walk.path;
    if (!strncmp(p, tide::dir, 8) || !strncmp(p, "M142", 4))
      continue;
    unsigned k = event == r134::Event::sf2                                ? 0
                 : event == r134::Event::dspreset                         ? 1
                 : event == r134::Event::other && r134::suffix(p, ".wav") ? 2
                                                                          : 3;
    if (k == 3)
      continue;
    ++counts[k];
    if (*library[k] || attempts[k] >= 32)
      continue;
    ++attempts[k];
    strcpy(library[k], p);
    bool good = streams[0].bind(vol) &&
                reader.load(source(k + 6), k == 2 ? alias : p, 0, 1, slot.s) ==
                    r134::Error::ok;
    if (!streams[0].close()) {
      ok = false;
      break;
    }
    if (!good)
      library[k][0] = 0;
  }
  ok = ok && vol.close(browser);
  snprintf(out, cap,
           "SCAN ok=%u end=%u steps=%u skipped=%u sf=%u ds=%u wav=%u "
           "loaded=%u%u%u\n",
           ok, complete, steps, browser.walk.skipped, counts[0], counts[1],
           counts[2], !!library[0][0], !!library[1][0], !!library[2][0]);
  if (!ok)
    finish();
}
unsigned capacity, rolling, sectors, maxSector;
bool selectPatch(unsigned p, unsigned pages, unsigned rolls) {
  quiet();
  if (!verified || p > 8 || pages > 64 || pages < 4 || rolls < 2 ||
      rolls >= pages || !disk.same())
    return false;
  unsigned t = now();
  const char *path = tide::patch;
  if (p >= 6) {
    if (!library[p - 6][0])
      return false;
    path = p == 8 ? alias : library[p - 6];
  } else if (p) {
    if (!job.pathFor(BANK_ID, r142::waveCount + p - 1))
      return false;
    path = job.path;
  }
  for (auto &s : streams)
    if (!s.bind(vol))
      return false;
  auto io = source(p);
  slot.ready = reader.load(io, path, 0, 1, slot.s) == r134::Error::ok &&
               r134::prime(io, slot.s, player, rolls, pages) == r134::Error::ok;
  if (!slot.ready || !stage.activate(slot, 1))
    return false;
  player.warm();
  program = p;
  capacity = pages;
  rolling = rolls;
  if (pages > 8)
    player.lookahead = std::min(player.lookahead, 6u);
  run = {};
  run.preload = now() - t;
  sectors = maxSector = disk.maxBlock = 0;
  run.readStart = disk.sectorReads;
  return true;
}
// A single in-flight R134 page. Only the loader may touch the volume
// between submit and completion. Neither core ever mutates the other's cache.
alignas(32) uint32_t workerStack[2048];
enum Status : unsigned { idle, loading, done, failed };
unsigned state;
Status status() { return Status(__atomic_load_n(&state, __ATOMIC_ACQUIRE)); }
void publish(Status x) {
  __atomic_store_n(&state, unsigned(x), __ATOMIC_RELEASE);
  __sev();
}
samples::Request request;
unsigned started, driverTime;
void loader() {
  for (;;) {
    if (status() != loading) {
      __wfe();
      continue;
    }
    unsigned t = now();
    auto io = program == 8 ? source(8)
                           : streams[capacity > 8 ? request.file % 5 : 0].io();
    bool ok = slot.s.read(io, request, page);
    driverTime = now() - t;
    publish(ok ? done : failed);
  }
}
unsigned workerUsed() {
  unsigned i = 16;
  while (i < 2048 && workerStack[i] == paint)
    ++i;
  return (2048 - i) * 4;
}
void drain() {
  while (status() == loading)
    tight_loop_contents();
  if (status() != idle) {
    slot.discard(1, request);
    publish(idle);
  }
}
bool refill() {
  render();
  Status ready = status();
  if (ready == loading)
    return true;
  if (ready == failed)
    return false;
  if (ready == done) {
    if (!slot.supply(1, request, page))
      return false;
    unsigned us = now() - started;
    if (run.fetches < 4096)
      latency[run.fetches] = std::min(65535u, us);
    run.worst = std::max(run.worst, us);
    run.bytes += request.size;
    run.ioUs += driverTime;
    run.fetches++;
    sectors = disk.sectorReads - run.readStart;
    maxSector = disk.maxBlock;
    publish(idle);
    render();
  }
  if (!running || run.checkedMs == run.ms || !player.active())
    return true;
  unsigned start = now();
  if (player.request()) {
    request = player.cache.request;
    started = now();
    publish(loading);
  } else
    run.checkedMs = run.ms;
  run.requestUs += now() - start;
  return true;
}
void startClock() {
  run.start = nextBlock = lastPoll = now();
  longestGap = 0;
  running = true;
}
void report(char *out, size_t cap, bool ok) {
  auto &s = player.stats;
  unsigned p95 = 0, resident = 0, held = 0;
  for (auto &k : player.keys)
    held += k.down;
  unsigned key = 60, velocity = 72;
  if (slot.ready && ok) {
    for (unsigned i = 0; i < slot.s.zones; i++)
      resident += slot.resident(i);
    for (unsigned i = 0; i < slot.s.zones; i++) {
      auto &z = player.index.zones[i];
      if (!(z.trigger & 1) && z.position <= 1 && z.high) {
        key = std::clamp(unsigned(z.root), unsigned(z.lo), unsigned(z.hi));
        velocity =
            std::clamp(72u, std::max(1u, unsigned(z.low)), unsigned(z.high));
        break;
      }
    }
  }
  unsigned tail = 0;
  if (ok && slot.ready)
    for (unsigned i = 0; i < slot.s.zones; i++)
      tail = std::max(tail, unsigned(player.index.zones[i].release));
  if (scripted && run.fetches && run.fetches <= 4096) {
    auto p = latency + (run.fetches * 95 + 99) / 100 - 1;
    std::nth_element(latency, p, latency + run.fetches);
    p95 = *p;
  }
  snprintf(out, cap,
           "PLAY ok=%u patch=%u pages=%u roll=%u mode=%u n=%u preload=%u ms=%u "
           "us=%u notes=%u off=%u attacks=%u peak=%u files=%u releases=%u "
           "held=%u active=%u steals=%u drop=%u clip=%u starve=%u missing=%u "
           "late=%u firstMiss=%u firstLate=%u zero=%u level=%u crc=%08x "
           "reads=%u bytes=%u sectors=%u p95=%u worst=%u sector=%u render=%u "
           "max=%u stack=%u resident=%u zones=%u warnings=%u io=%u worker=%u "
           "key=%u velocity=%u tail=%u cursors=%u schedule=%u\n",
           ok, program, capacity, player.cache.count, run.mode, run.keys,
           run.preload, run.ms, run.elapsed, run.attacks, run.offs, s.attacks,
           s.peakVoices, run.files, s.releases, held, player.active(), s.steals,
           s.dropped, s.clipped, s.starved, s.missing, run.late, run.firstMiss,
           run.firstLate, run.silentBlocks, run.peak, unsigned(~run.crc),
           run.fetches, run.bytes, sectors, p95, run.worst, maxSector,
           run.renderUs, run.maxRender, stackUsed(), resident, slot.s.zones,
           slot.s.warnings, run.ioUs, workerUsed(), key, velocity, tail,
           run.cursors, run.requestUs);
}
void score(unsigned p, unsigned mode, unsigned n, unsigned pages,
           unsigned rolls, char *out, size_t cap) {
  bool ok = mode <= 3 && n >= 1 && n <= 8 && selectPatch(p, pages, rolls);
  if (ok) {
    scripted = true;
    run.mode = mode;
    run.keys = n;
    startClock();
    render();
    while (running && ok)
      ok = save_poll() && refill();
    while (ok && int32_t(now() - nextBlock) < 0)
      ok = save_poll();
    run.elapsed = now() - run.start;
    drain();
  }
  report(out, cap, ok);
  quiet();
  if (!ok)
    finish();
}
} // namespace

extern "C" bool play_packet(const uint8_t *p) {
  if (!armed)
    return false;
  expiry = now() + idleLimit;
  unsigned type = p[1] >> 4, k = p[2], v = p[3];
  if (type == 12 && k <= 8) {
    stage.panic();
    requested = k;
    running = false;
  } else if (type == 11 && (k == 120 || k == 123)) {
    stage.panic();
    running = false;
  } else if (type == 11 && k == 64)
    stage.sustain(v >= 64);
  else if (type == 9 && v) {
    if (!running)
      startClock();
    stage.note(k, v);
    ++run.attacks;
  } else if (type == 8 || type == 9) {
    stage.off(k);
    ++run.offs;
  }
  return true;
}
extern "C" void file_idle() {
  static bool painted;
  if (!painted) {
    disk.service = save_poll;
    markStack();
    for (auto &x : workerStack)
      x = paint;
    multicore_launch_core1_with_stack(loader, workerStack, sizeof workerStack);
    painted = true;
  }
  if ((armed || verified || (status() == idle && disk.online)) &&
      (!stdio_usb_connected() || int32_t(now() - expiry) >= 0)) {
    finish();
    return;
  }
  if (!armed)
    return;
  if (requested != 99) {
    unsigned p = requested;
    if (!selectPatch(p, capacity, rolling)) {
      finish();
      return;
    }
    armed = true;
  }
  if (!refill())
    finish();
}
extern "C" bool file_command(const char *s, char *out, size_t cap) {
  unsigned patch, mode, n, pages, rolls;
  if (!strcmp(s, "off")) {
    finish();
    strcpy(out, "OK off\n");
    return true;
  }
  if (!strcmp(s, "sd") || !strncmp(s, "read ", 5)) {
    strcpy(out, "Disabled\n");
    return true;
  }
  if (!strcmp(s, "meter")) {
    if (armed && player.active()) {
      render();
      snprintf(out, cap, "LIVE ok=1 patch=%u active=%u releases=%u level=%u\n",
               program, player.active(), player.stats.releases, run.peak);
      return true;
    }
    running = false;
    report(out, cap, armed);
    return true;
  }
  begin();
#if PREPARE
  if (!strcmp(s, "preview"))
    preview(out, cap);
  else if (!strcmp(s, GRANT))
    prepare(out, cap);
  else
#endif
      if (!strcmp(s, "open")) {
    memset(library, 0, sizeof library);
    unsigned t = now();
    verified = mount() && verify();
    snprintf(out, cap, "OPEN ok=%u protected=%u us=%u stack=%u\n", verified,
             !disk.writable(), now() - t, stackUsed());
    if (!verified)
      finish();
  } else if (verified && !strcmp(s, "scan"))
    browse(out, cap);
  else if (verified && sscanf(s, "score %u %u %u %u %u", &patch, &mode, &n,
                              &pages, &rolls) == 5)
    score(patch, mode, n, pages, rolls, out, cap);
  else if (verified && sscanf(s, "play %u", &patch) == 1) {
    armed = selectPatch(patch, 64, 16);
    report(out, cap, armed);
    if (!armed)
      finish();
  } else {
    busy = false;
    return false;
  }
  busy = false;
  return true;
}
