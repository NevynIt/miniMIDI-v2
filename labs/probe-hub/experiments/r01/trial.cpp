// Quiet-room follow-up. Minimal UART fixture. No PWM, card, USB, monitor route
// or replay command.
#include "duplex.pio.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "transport.pio.h"
#include "wave.hpp"
#include "yd_bench.hpp"
#include <cstdio>
#include <cstring>

using namespace r01;
namespace {
constexpr unsigned sm = 0;
constexpr unsigned mask = (1u << yd::d0) | (1u << yd::d1) | (1u << yd::d2);
constexpr uint32_t clocks = (1u << yd::audio_bclk) | (1u << yd::audio_ws);
constexpr uint32_t data = 1u << yd::amp_data;
char uid[17], id[64], role;
bool allowed;
unsigned lane, offset, chan;
alignas(4096) volatile uint32_t rx[1024];
uint32_t tone[frames];
int32_t clip[frames]; // volatile storage in SRAM only, raw signed 24-bit values
bool available;
uint32_t recorded;
void erase() {
  available = false;
  for (volatile int32_t &v : clip)
    v = 0;
}
void send(const char *s) {
  uart_puts(uart0, s);
  uart_putc_raw(uart0, '\n');
}
void idle() {
  // SIO drives both clocks and amp DIN low. GP22 is not connected.
  for (unsigned i = yd::audio_bclk; i <= yd::amp_data; i++) {
    if (role == 'B' && i == yd::amp_data)
      continue;
    gpio_put(i, false);
    gpio_set_dir(i, true);
    gpio_set_function(i, GPIO_FUNC_SIO);
  }
}
void prepare() {
  bool b = role == 'B';
  uint32_t pins = clocks | (b ? 0 : data);
  pio_sm_set_enabled(pio0, sm, false);
  pio_sm_set_pins_with_mask(pio0, sm, 0, pins);
  pio_sm_set_pindirs_with_mask(pio0, sm, pins, pins);
  for (unsigned i = yd::audio_bclk; i <= (b ? yd::audio_ws : yd::amp_data); i++)
    pio_gpio_init(pio0, i);
  auto cfg = b ? capture_program_get_default_config(offset)
               : duplex_program_get_default_config(offset);
  sm_config_set_in_pins(&cfg, yd::mic_data);
  sm_config_set_in_shift(&cfg, false, true, 32);
  sm_config_set_sideset_pins(&cfg, yd::audio_bclk);
  sm_config_set_clkdiv(&cfg, clock_get_hz(clk_sys) / 12288000.f);
  if (b)
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_RX);
  else {
    sm_config_set_out_pins(&cfg, yd::amp_data, 1);
    sm_config_set_out_shift(&cfg, false, false, 32);
  }
  pio_sm_init(pio0, sm, offset, &cfg);
  // Execute with side-set 0, clocks held low until the shared start.
  pio_sm_exec(pio0, sm, pio_encode_set(pio_x, b ? 30 : 0));
  if (!b) {
    pio_sm_exec(pio0, sm, pio_encode_set(pio_y, 30));
    pio_sm_exec(pio0, sm, pio_encode_pull(false, false)); // word 0 from X
    for (int i = 1; i < 5; i++)
      pio_sm_put(pio0, sm, 0);
  }
  auto conf = dma_channel_get_default_config(chan);
  channel_config_set_read_increment(&conf, false);
  channel_config_set_write_increment(&conf, true);
  channel_config_set_ring(&conf, true, 12);
  channel_config_set_dreq(&conf, pio_get_dreq(pio0, sm, false));
  dma_channel_configure(chan, &conf, rx, &pio0->rxf[sm], UINT32_MAX, true);
  pio0->fdebug = 0xffffffff;
}
void silence() {
  // Withdraw ready immediately. No new TX words. PULL NOBLOCK supplies
  // intact silent slots after the current word and at most four queued.
  gpio_put(lane, false);
  busy_wait_us_32(3000);
  pio_sm_set_enabled(pio0, sm, false);
  pio_sm_set_pins_with_mask(pio0, sm, 0, clocks | ((role == 'B') ? 0 : data));
  idle();
  dma_channel_abort(chan);
  pio_sm_clear_fifos(pio0, sm);
  for (auto &word : rx)
    word = 0;
}
struct Level {
  uint32_t max = 0;
  uint64_t energy = 0;
  void add(unsigned a) {
    if (a > max)
      max = a;
    energy += uint64_t(a) * a;
  }
};
struct Service {
  uint32_t heard = time_us_32(), sent = heard;
  bool go = false;
  bool tick(bool wait = false) {
    uint32_t t = time_us_32();
    while (uart_is_readable(uart0)) {
      int c = uart_getc(uart0);
      if (c == '.')
        heard = t;
      else if (c == 'G' && wait && !go)
        go = true;
      else
        return false; // ! or any unexpected byte
    }
    if (t - heard > 50000)
      return false;
    if (t - sent >= 10000 && uart_is_writable(uart0)) {
      uart_putc_raw(uart0, '+');
      sent = t;
    }
    watchdog_update();
    return true;
  }
};
// Silence-only statistics. No waveform leaves a board during meter tests.
struct Window {
  Level level;
  int64_t sum = 0;
};
constexpr unsigned width = fs / 50;
static_assert(total == width * 21);
Window windows[total / width];

void run(char src, unsigned db, bool shifted = false) {
  const bool solo = src == 'M', drive = src == role, mic = role != 'C',
             save = mic && (src == 'A' || src == 'C');
  erase();
  for (auto &w : windows)
    w = {};
  if (drive)
    for (unsigned i = 0; i < frames; i++)
      tone[i] = uint32_t(sample(i, db, shifted)) << 8;
  watchdog_update();
  prepare();
  Service host;
  uint32_t arm = time_us_32();
  if (!solo && role != 'A')
    gpio_put(lane, true);
  send("READY");
  const char *fault = nullptr;
  while (true) {
    if (!host.tick(true) || time_us_32() - arm > 400000) {
      fault = "disarm";
      break;
    }
    if (!solo && role != 'A') {
      if (gpio_get(yd::d0))
        break;
    } else if (host.go) {
      if (!solo) {
        if ((gpio_get_all() & (mask & ~(1u << yd::d0))) !=
            (mask & ~(1u << yd::d0)))
          fault = "unready";
        else
          gpio_put(yd::d0, true);
      }
      break;
    }
  }
  uint32_t pos = 0, tx = 5, maxgap = 0, queued = 0, nonzero = 0, changes = 0,
           right = 0, clipped = 0, miss = 0, previous = 0;
  Level pre, on, after;
  uint32_t start = time_us_32(), last = start;
  if (!fault)
    pio_sm_set_enabled(pio0, sm, true);
  while (!fault && pos < 2 * total) {
    uint32_t now = time_us_32();
    if (now - last > maxgap)
      maxgap = now - last;
    last = now;
    if (!host.tick() || now - start > 450000) {
      fault = "timeout";
      break;
    }
    if (!solo && pos < 2 * (total - 96) && (gpio_get_all() & mask) != mask) {
      fault = "peer";
      break;
    }
    if (role != 'B') {
      if (pio_sm_is_tx_fifo_empty(pio0, sm)) {
        fault = "starved";
        break;
      }
      while (!pio_sm_is_tx_fifo_full(pio0, sm)) {
        uint32_t f = tx++ / 2;
        pio_sm_put(pio0, sm,
                   drive && f >= onset && f < end ? tone[f - onset] : 0);
      }
    }
    uint32_t stop = (~dma_channel_hw_addr(chan)->transfer_count) & ~1u;
    uint32_t backlog = stop - pos;
    if (backlog > queued)
      queued = backlog;
    if (backlog >= 1024 || (pio0->fdebug & 1)) {
      miss = backlog / 2;
      fault = "rx";
      break;
    }
    while (pos < stop && pos < 2 * total) {
      unsigned f = pos / 2;
      int32_t v = int32_t(rx[pos & 1023]) >> 8;
      uint32_t r = rx[(pos + 1) & 1023] >> 16;
      pos += 2;
      if (!mic)
        continue;
      uint32_t a = v < 0 ? -v : v;
      if (a >= 8388352)
        clipped++;
      if (a >= limit) {
        fault = "peak";
        break;
      }
      if (!db) {
        auto &w = windows[f / width];
        w.level.add(a);
        w.sum += v;
      }
      if (f < warm)
        continue;
      right += r != 0;
      if (f < onset) {
        pre.add(a);
        nonzero += v != 0;
        changes += uint32_t(v) != previous;
        previous = v;
        if (f == onset - 96 && (changes < 100 || right > 0)) {
          fault = "input";
          break;
        }
      } else if (f < end) {
        on.add(a);
        if (save)
          clip[f - onset] = v;
      } else if (f >= post)
        after.add(a);
    }
  }
  uint32_t elapsed = time_us_32() - start;
  silence();
  watchdog_update();
  if (!fault && (right || elapsed < 419500 || elapsed > 420500))
    fault = "timing";
  if (!fault && save) {
    available = true;
    recorded = time_us_32();
  } else
    erase();
  char msg[512];
  snprintf(msg, sizeof msg,
           "END %s %c %c %u frames=%u elapsed=%u gap=%u queued=%u lost=%u "
           "clip=%u right=%u nonzero=%u changes=%u floor=%u,%llu "
           "signal=%u,%llu post=%u,%llu",
           fault ? fault : "ok", role, src, db, pos / 2, elapsed, maxgap,
           queued / 2, miss, clipped, right, nonzero, changes, pre.max,
           pre.energy, on.max, on.energy, after.max, after.energy);
  uart_puts(uart0, msg);
  if (!fault && mic && !db) {
    uart_puts(uart0, " bins=");
    for (auto &w : windows) {
      watchdog_update();
      snprintf(msg, sizeof msg, "%u,%llu,%lld/", w.level.max, w.level.energy,
               w.sum);
      uart_puts(uart0, msg);
    }
  }
  send(shifted ? " hz=1200" : (db ? " hz=1000" : " hz=0"));
}
void fetch() {
  if (!available || time_us_32() - recorded > 8000000) {
    erase();
    return send("EMPTY");
  }
  auto bytes = reinterpret_cast<const uint8_t *>(clip);
  uint32_t crc = 0xffffffff;
  for (unsigned i = 0; i < sizeof clip; i++) {
    crc ^= bytes[i];
    for (unsigned j = 0; j < 8; j++)
      crc = (crc >> 1) ^ ((0u - (crc & 1u)) & 0xedb88320u);
  }
  char msg[40];
  snprintf(msg, sizeof msg, "PCM %08lx", static_cast<unsigned long>(~crc));
  send(msg);
  for (unsigned i = 0; i < sizeof clip; i++) {
    watchdog_update();
    if (uart_is_readable(uart0))
      break;
    uart_putc_raw(uart0, bytes[i]);
  }
  erase();
}
void command(const char *s) {
  if (!allowed)
    return send("REJECT");
  if (!strcmp(s, "who")) {
    char msg[96];
    snprintf(msg, sizeof msg, "R30 idle %s %c %s %u", R01_SOURCE, role, uid,
             clock_get_hz(clk_sys));
    return send(msg);
  }
  if (!strcmp(s, "get"))
    return fetch();
  if (!strcmp(s, "meter") && role != 'C')
    return run('M', 0);
  if (!strcmp(s, "zero"))
    return run('Z', 0);
  // Duplicate the fields to reject a corrupted UART command.
  if (strlen(s) == 13 && !memcmp(s, "arm ", 4) &&
      (s[4] == 'A' || s[4] == 'C') && (s[7] == 'N' || s[7] == 'S') &&
      s[8] == ' ' && !memcmp(s + 4, s + 9, 4) && s[5] >= '4' && s[5] <= '7' &&
      s[6] >= '0' && s[6] <= '9') {
    unsigned db = (s[5] - '0') * 10 + s[6] - '0';
    if (valid(db))
      return run(s[4], db, s[7] == 'S');
  }
  send("REJECT");
}
} // namespace
int main() {
  // RP2350 / Pico 2 build is uncommissioned. It never gets a live role.
#if PICO_RP2040
  set_sys_clock_khz(120000, true);
#endif
  pico_get_unique_board_id_string(uid, sizeof uid);
  for (unsigned pin = yd::id0; pin <= yd::id1; pin++) {
    gpio_init(pin);
    gpio_pull_up(pin);
  }
  busy_wait_ms(1);
  auto first = gpio_get_all();
  busy_wait_ms(1);
  auto code = yd::identify(first, gpio_get_all());
  role = yd::roles[code].name;
  snprintf(id, sizeof id, "YD role=%c id=%u uid=%s", role, unsigned(code), uid);
  uart_init(uart0, 115200);
  gpio_pull_up(yd::uart_rx);
  gpio_set_function(yd::uart_tx, GPIO_FUNC_UART);
  gpio_set_function(yd::uart_rx, GPIO_FUNC_UART);
  const char *ids[] = {"5044187888936B1C", "50447350C057631C",
                       "5044187858B16B0C"};
#if PICO_RP2040
  allowed = code != 3 && !strcmp(uid, ids[role - 'A']) &&
            clock_get_hz(clk_sys) == 120000000;
#else
  allowed = false;
#endif
  if (allowed) {
    lane = yd::d0 + (role - 'A');
    for (unsigned i = yd::d0; i <= yd::d2; i++) {
      gpio_init(i);
      gpio_pull_down(i);
    }
    gpio_put(lane, false);
    gpio_set_dir(lane, true);
    idle();
    pio_gpio_init(pio0, yd::mic_data);
    gpio_pull_down(yd::mic_data);
    chan = dma_claim_unused_channel(true);
    offset =
        pio_add_program(pio0, role == 'B' ? &capture_program : &duplex_program);
  }
  watchdog_enable(150, false);
  unsigned n = 0;
  char line[24];
  for (;;) {
    watchdog_update();
    if (available && time_us_32() - recorded > 8000000)
      erase();
    if (!uart_is_readable(uart0))
      continue;
    int c = uart_getc(uart0);
    if (c == '!' || c == '?') {
      erase();
      n = 0;
      send(c == '?' ? id : "IDLE");
    } else if (c == '.' && n == 0)
      continue;
    else if (c == '\n') {
      line[n] = 0;
      if (n)
        command(line);
      n = 0;
    } else if (n < sizeof line - 1)
      line[n++] = c;
  }
}
