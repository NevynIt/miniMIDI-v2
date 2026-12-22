#include "../r88/hooks.hpp"
#include "api.hpp"
#include "card.hpp"
#include "engine.hpp"
#include "pico/bootrom.h"
#include "pico/unique_id.h"
#include "r134/audio.hpp"
#include "sd.hpp"
#include "tusb.h"
#include <atomic>
#include <malloc.h>
#include <unistd.h>

namespace studio {
bool locked();
}
namespace pi {
static_assert(FF_FS_READONLY);
extern "C" uint32_t __StackTop[], __StackBottom[];
extern "C" char __StackLimit;
constexpr unsigned mark = 0xa537cd62;
static uint32_t *audioStack;
void paint(uint32_t *s) {
  audioStack = s;
  uintptr_t sp;
  asm volatile("mov %0, sp" : "=r"(sp));
  for (volatile uint32_t *p = __StackBottom + 16; uintptr_t(p) + 128 < sp; ++p)
    *p = mark;
  std::fill_n(s, 9216, mark);
}
void measureAudio() {
  uintptr_t sp;
  asm volatile("mov %0, sp" : "=r"(sp));
  for (volatile uint32_t *p = audioStack + 6144; uintptr_t(p) + 128 < sp; ++p)
    *p = mark;
}
static unsigned high(volatile uint32_t *p, volatile uint32_t *end) {
  while (p < end && *p == mark)
    ++p;
  return 4 * (end - p);
}
unsigned available() {
  return uintptr_t(&__StackLimit) - uintptr_t(sbrk(0)) + mallinfo().fordblks;
}
static void reply(const char *s) {
  tud_cdc_write_str(s);
  tud_cdc_write_char('\n');
}
static files::PiZero disk;
static files::Store vol;
static bool shared, checked, raw;
static unsigned served;
void betweenSectors() {
  if (!raw && tud_task_event_ready())
    tud_task_ext(0, false);
}
unsigned blocks() { return shared && disk.session() ? disk.capacity : 0; }
void eject() { shared = false; }
bool sector(unsigned b, void *out) {
  if (b >= blocks() || raw)
    return false;
  raw = true;
  bool ok = disk.get(b, static_cast<uint8_t *>(out), 1);
  raw = false;
  if (ok)
    ++served;
  return ok;
}
// Single producer per direction. Only core 1 touches voices or the cache.
// Core 0 owns FatFs and USB and publishes one completed page at a time.
enum Transfer : unsigned { idle, requested, filled, fault };
struct Bank {
  r134::Slot slot;
  files::Sampler stream;
  samples::Request q;
  uint8_t page[r134::Chunk];
  uint32_t events[32]{};
  std::atomic<unsigned> head{}, tail{}, state{}, kill{};
  std::atomic<unsigned> voices{}, starved{}, peak{}, attacks{}, worst{};
  unsigned patch, bytes, pages, fetches{}, errors{};
  ~Bank() {
    stream.close();
    free(slot.player.cache.pcm);
  }
};
static std::atomic<Bank *> current{};
static bool swap(Bank *b) {
  if (!parkAudio(true))
    return false;
  Bank *old = current.load();
  current.store(b);
  parkAudio(false);
  if (old) {
    old->~Bank();
    free(old);
  }
  return true;
}
void panic() {
  if (auto b = current.load())
    b->kill.store(1);
}
bool sampler() { return current.load() != nullptr; }
bool running() { return current.load() || busActive(); }
bool packet(const uint8_t *p) {
  Bank *b = current.load();
  if (!b || (p[0] >> 4) != 1)
    return false;
  unsigned i = b->head.load();
  if (i - b->tail.load() == 32) {
    panic();
    return true;
  }
  b->events[i % 32] =
      unsigned(p[1] >> 4) | (unsigned(p[2]) << 8) | (unsigned(p[3]) << 16);
  b->head.store(i + 1);
  return true;
}
__attribute__((section(".time_critical.mix146"))) static void
render(Bank &b, engine::Frame *frames) {
  auto t = time_us_32();
  auto &player = b.slot.player;
  unsigned state = b.state.load();
  if (state == filled || state == fault) {
    if (state == fault || !b.slot.supply(1, b.q, b.page)) {
      b.slot.discard(1, b.q);
      player.silence();
    }
    b.state.store(idle);
  }
  if (b.kill.load()) {
    player.silence();
    b.tail.store(b.head.load());
    b.kill.store(0);
  }
  unsigned i = b.tail.load();
  for (unsigned n = 0; n < 3 && i != b.head.load(); n++) {
    auto e = b.events[i++ % 32];
    unsigned key = e >> 8 & 127, v = e >> 16 & 127;
    switch (e & 15) {
    case 8:
      player.off(key);
      break;
    case 9:
      player.note(key, v);
      break;
    case 11:
      if (key == 64)
        player.sustain(v >= 64);
      if (key == 120 || key == 123)
        player.silence();
      break;
    }
  }
  b.tail.store(i);
  if (player.active()) {
    int16_t l[64], r[64];
    player.render(l, r);
    int gain = (sampleVolume() * 32768) / 90;
    for (unsigned j = 0; j < 64; j++) {
      auto *a = frames[j].sample;
      a[0] = std::clamp(int(a[0]) + ((l[j] * gain) >> 15), -32768, 32767);
      a[1] = std::clamp(int(a[1]) + ((r[j] * gain) >> 15), -32768, 32767);
    }
    if (b.state.load() == idle && player.request()) {
      b.q = player.cache.request;
      b.state.store(requested);
    }
  }
  b.voices.store(player.active());
  b.starved.store(player.stats.starved);
  b.peak.store(player.stats.peakVoices);
  b.attacks.store(player.stats.attacks);
  b.worst.store(std::max(b.worst.load(), unsigned(time_us_32() - t)));
}
void mix(void *data) {
  if (auto b = current.load())
    render(*b, static_cast<engine::Frame *>(data));
  route(data);
}
void poll() {
  hostPoll();
  panelPoll();
  busPoll();
  auto b = current.load();
  if (b && b->state.load() == requested) {
    bool ok = b->slot.s.read(b->stream.io(), b->q, b->page);
    ++b->fetches;
    if (!ok)
      ++b->errors;
    b->state.store(ok ? filled : fault);
  }
}
void close() {
  busStop();
  eject();
  if (current.load() && !swap(nullptr))
    return;
  checked = false;
  vol.detach();
  disk.stop();
}
static bool mount() {
  if (checked)
    return disk.same();
  if (studio::locked())
    return false;
  if (!disk.start() || !vol.mount(disk))
    return false;
  static_assert(sizeof(r142::Card) + 256 <= 24576);
  auto *job = new (audioStack + 64) r142::Card{};
  checked = job && !vol.writing && !disk.writable() && job->source(vol) &&
            job->verify(vol, BANK_ID) && disk.same();
  job->~Card();
  if (!checked)
    close();
  return checked;
}
static const char *select(unsigned patch, unsigned pages, unsigned voices) {
  if (!checked || patch > 5 || pages < 4 || pages > R12_PAGES || voices < 1 ||
      voices > 8)
    return "ERR range or closed";
  unsigned bytes =
      sizeof(Bank) + voices * sizeof(samples::Voice) + pages * r134::Chunk;
  if (studio::locked())
    return "ERR project in use";
  if (available() < bytes + 4096)
    return "ERR memory";
  auto pcm = static_cast<uint8_t *>(malloc(pages * r134::Chunk));
  if (!pcm)
    return "ERR memory";
  void *mem = malloc(bytes - pages * r134::Chunk);
  if (!mem) {
    free(pcm);
    return "ERR memory";
  }
  auto *b = new (mem) Bank{};
  b->patch = patch;
  b->bytes = bytes;
  b->pages = pages;
  auto &player = b->slot.player;
  auto *v = reinterpret_cast<samples::Voice *>(b + 1);
  for (unsigned i = 0; i < voices; i++)
    new (v + i) samples::Voice{};
  player.voices = {v, voices};
  player.limit = voices;
  player.cache.pcm = pcm;
  char path[64];
  if (patch)
    snprintf(path, sizeof path, "%s/%s", BANK_DIR,
             r142::name(r142::waveCount + patch - 1));
  else
    strcpy(path, tide::patch);
  // R88 uses the bottom 24 KiB of the boot stack between audio turns.
  // Only a foreground command owns it here. Leave the Lua guard intact.
  static_assert(sizeof(r134::Reader) + 256 <= 24576);
  auto reader = new (audioStack + 64) r134::Reader{};
  auto io = b->stream.io();
  bool ok = reader && disk.same() && b->stream.bind(vol) &&
            reader->load(io, path, 0, 1, b->slot.s) == r134::Error::ok;
  reader->~Reader();
  if (ok && r134::prime(io, b->slot.s, player, std::min(6u, pages / 2),
                        pages) == r134::Error::ok) {
    player.warm();
    b->slot.ready = true;
    if (swap(b))
      return "OK sample B";
  }
  b->~Bank();
  free(b);
  return "ERR preload";
}
bool command(const char *s) {
  char out[256], uid[17];
  pico_get_unique_board_id_string(uid, sizeof uid);
  unsigned p, n, v;
  char extra;
  if (!strcmp(s, "id"))
    snprintf(out, sizeof out, "chip=RP2040 uid=%s via=usb build=Studio146",
             uid);
  else if (!strncmp(s, "ping ", 5))
    snprintf(out, sizeof out, "pong %.20s %s usb", s + 5, uid);
  else if (!strcmp(s, "reboot") || !strcmp(s, "bootsel")) {
    close();
    snprintf(out, sizeof out, "OK %s %s", s, uid);
    reply(out);
    tud_cdc_write_flush();
    auto until = make_timeout_time_ms(100);
    while (!time_reached(until))
      tud_task_ext(0, false);
    tud_disconnect();
    busy_wait_ms(25);
    if (*s == 'b')
      reset_usb_boot(0, 0);
    watchdog_reboot(0, 0, 1);
    while (true)
      tight_loop_contents();
  } else if (!strcmp(s, "health")) {
    auto b = current.load();
    snprintf(out, sizeof out,
             "Studio146 free=%u main=%u audio=%u sd=%u share=%u reads=%u "
             "patch=%u bytes=%u active=%u hits=%u peak=%u fetch=%u errors=%u "
             "starve=%u maxus=%u",
             available(), high(__StackBottom + 16, __StackTop),
             high(audioStack + 6144, audioStack + 9216), checked, shared,
             served, b ? b->patch : 99, b ? b->bytes : 0,
             b ? b->voices.load() : 0, b ? b->attacks.load() : 0,
             b ? b->peak.load() : 0, b ? b->fetches : 0, b ? b->errors : 0,
             b ? b->starved.load() : 0, b ? b->worst.load() : 0);
  } else if (!strcmp(s, "open"))
    strcpy(out, mount() ? "OK checked" : "ERR SD");
  else if (!strcmp(s, "share on") && checked && disk.same()) {
    shared = true;
    strcpy(out, "OK read-only");
  } else if (!strcmp(s, "share off")) {
    eject();
    strcpy(out, "OK");
  } else if (sscanf(s, "play %u %u %u %c", &p, &n, &v, &extra) == 3)
    strcpy(out, select(p, n, v));
  else if (!strcmp(s, "off")) {
    close();
    strcpy(out, current.load() ? "ERR busy" : "OK");
  } else if (!strcmp(s, "unload"))
    strcpy(out, swap(nullptr) ? "OK" : "ERR busy");
  else
    return panelCommand(s) || hostCommand(s) || busCommand(s);
  reply(out);
  return true;
}
} // namespace pi
