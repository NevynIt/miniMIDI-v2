// Adapted from Probe Hub 944f99f, experiments/r01, for a bounded APC take.
#include "duplex.pio.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "hardware/structs/timer.h"
#include "transport.pio.h"
#include "wave.hpp"
#include <initializer_list>
#include "yd_bench.hpp"
#include <cstdio>
#include <cstring>

using namespace r01;
extern "C" {
char __uninitialized_ram(r20_uid)[17];
}
namespace {
constexpr unsigned sm = 0;
constexpr unsigned mask = (1u << yd::d0) | (1u << yd::d1);
constexpr uint32_t clocks = (1u << yd::audio_bclk) | (1u << yd::audio_ws);
constexpr uint32_t data = 1u << yd::amp_data;
char role;
unsigned lane, offset, chan;
alignas(4096) volatile uint32_t rx[1024];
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
  auto cfg =
      b ? capture_program_get_default_config(offset) : duplex_program_get_default_config(offset);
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

// 384 local frames per packet. The host can return only quiet mono samples.
// The two mic streams go to the recorder only. Neither feeds the player.
constexpr unsigned block = 384, delayBlocks = 5, packet = 70;
// Unity through K8=88. Upper travel adds up to 40 dB to the bench
// monitor only. Rise is limited to 0.5 dB per 128 ms, cuts are immediate.
constexpr int monitor[] = {
    64,   68,   72,   76,   81,   85,   90,   96,   101,  107,  114,  121,  128,  135,
    143,  152,  161,  170,  180,  191,  202,  214,  227,  241,  255,  270,  286,  303,
    321,  340,  360,  381,  404,  428,  453,  480,  508,  538,  570,  604,  640,  678,
    718,  761,  806,  853,  904,  958,  1014, 1074, 1138, 1206, 1277, 1353, 1433, 1518,
    1608, 1703, 1804, 1911, 2024, 2144, 2271, 2405, 2548, 2699, 2859, 3028, 3208, 3398,
    3599, 3812, 4038, 4277, 4531, 4799, 5084, 5385, 5704, 6042, 6400,
};
constexpr unsigned top = sizeof(monitor) / sizeof(*monitor) - 1;
static_assert(127 * monitor[top] < 838861); // below 10% full-scale peak
static_assert(127LL * monitor[top] * 480 < 2147483647LL);
uint8_t highest;
uint8_t trims[8];
int32_t reference[frames];
int8_t fifo[8][64];
uint8_t out[packet], in[68];
uint32_t queued, played, heard, inCount, outCount;
uint8_t ca, cb;

void sum(uint8_t v, uint8_t &a, uint8_t &b) {
  unsigned u = a + v;
  a = u >= 255 ? u - 255 : u;
  u = a + b;
  b = u >= 255 ? u - 255 : u;
}
uint8_t encode(int32_t sample) {
  unsigned a = sample < 0 ? -sample : sample;
  if (a < 16)
    return (sample < 0 ? 128 : 0) | (a >> 1);
  unsigned e = 28 - __builtin_clz(a);
  return (sample < 0 ? 128 : 0) | ((e > 15 ? 15 : e) << 3) | ((a >> e) & 7);
}
// Each return packet contains the sequence mod 255, master and attack flag,
// 64 samples offset by 127 and a two-byte Fletcher checksum. FF always mutes.
bool service(bool stream) {
  if (outCount < packet && uart_is_writable(uart0))
    uart_putc_raw(uart0, out[outCount++]);
  if (!uart_is_readable(uart0))
    return true;
  unsigned v = uart_get_hw(uart0)->dr;
  if (v >= 255)
    return false;
  if (role == 'B' || !stream) {
    if (v != '.')
      return false;
    heard = time_us_32();
    return true;
  }
  in[inCount++] = v;
  if (inCount <= 66)
    sum(v, ca, cb);
  if (inCount == 68) {
    if (ca != in[66] || cb != in[67] || in[0] != queued % 255)
      return false;
    inCount = ca = cb = 0;
    heard = time_us_32();
    ++queued;
  }
  return true;
}

bool attack[8];
void run(unsigned seconds, unsigned db, bool solo) {
  const bool live = seconds != 0;
  const unsigned length = live ? seconds * fs : 54 * block;
  const bool speaker = role == 'A';
  if (!live && db && speaker)
    for (unsigned i = 0; i < frames; i++)
      reference[i] = sample(i, db);
  memset(fifo, 0, sizeof fifo);
  memset(attack, 0, sizeof attack);
  queued = played = inCount = ca = cb = highest = 0;
  outCount = packet;
  watchdog_update();
  prepare();
  uint32_t arm = time_us_32();
  if (!solo && !speaker)
    gpio_put(lane, true);
  send("READY");
  bool ok = false;
  while (time_us_32() - arm < 250000) {
    watchdog_update();
    if (!solo && !speaker && gpio_get(yd::d0)) {
      ok = true;
      break;
    }
    if (!uart_is_readable(uart0))
      continue;
    int token = uart_getc(uart0);
    if (token == '.')
      continue;
    if (token != 'G')
      break;
    if (solo)
      ok = true;
    else if (speaker && gpio_get(yd::d1)) {
      gpio_put(lane, true);
      ok = true;
    }
    break;
  }
  int fault = ok ? 0 : 1;
  uint32_t pos = 0, tx = 5, peak = 0, maxgap = 0, varying = 0, framesOut = 0;
  uint32_t start = heard = time_us_32(), last = start;
  int32_t prior = 0, part = 0, signal = 0, from = 0, to = 0;
  unsigned t = 0, interp = 0, decay = frames + fs, div = 0, gain = 0;
  uint8_t a = 0, b = 0;
  if (!fault)
    pio_sm_set_enabled(pio0, sm, true);
  while (!fault && pos < length * 2) {
    uint32_t now = time_us_32();
    if (now - last > maxgap)
      maxgap = now - last;
    last = now;
    watchdog_update();
    if (now - heard > 50000 || now - start > length / 48 * 1000 + 12000) {
      fault = 2;
      break;
    }
    if (!solo && pos < 2 * (length - 192) && (gpio_get_all() & mask) != mask) {
      fault = 3;
      break;
    }
    auto before = queued;
    if (!service(live)) {
      fault = 4;
      break;
    }
    if (queued != before) {
      if (before < played || before >= played + 8) {
        fault = 5;
        break;
      }
      attack[before % 8] = in[1] >= 127;
      trims[before % 8] = in[1] % 127;
      for (int j = 0; j < 64; j++)
        fifo[before % 8][j] = int(in[j + 2]) - 127;
    }
    if (speaker) {
      if (pio_sm_is_tx_fifo_empty(pio0, sm)) {
        fault = 6;
        break;
      }
      while (!pio_sm_is_tx_fifo_full(pio0, sm)) {
        const unsigned f = tx / 2;
        if (!(tx & 1)) {
          signal = 0;
          if (!live && db && f >= onset && f < end)
            signal = reference[f - onset];
          if (live && f >= delayBlocks * block && f < length) {
            if (t == 0 && !interp) {
              if (played >= queued) {
                fault = 7;
                break;
              }
              const int main = trims[played % 8];
              unsigned target = main <= 88 ? 0 : (main - 88) * top / 38;
              if (gain > target)
                gain = target;
              else if (gain < target && played % 16 == 0)
                ++gain;
              if (gain > highest)
                highest = gain;
              if (attack[played % 8] && f > fs / 5 && f + frames + fs / 8 < length &&
                  decay >= frames + 768)
                decay = 0;
            }
            if (!interp) {
              from = to;
              to = fifo[played % 8][t];
            }
            // Linear interpolation, bounded peak and 160 ms strikes. At least
            // 16 ms silence between strikes. No loops or sustained drive.
            if (decay < frames) {
              const int edge = decay < frames - 1 - decay ? decay : frames - 1 - decay;
              signal = (from * (5 - int(interp)) + to * (1 + int(interp))) * monitor[gain] / 6;
              if (edge < 480)
                signal = signal * edge / 480;
              if (signal)
                ++framesOut;
            }
            if (++interp == 6) {
              interp = 0;
              if (++t == 64) {
                t = 0;
                ++played;
              }
            }
            ++decay;
          }
        }
        pio_sm_put(pio0, sm, uint32_t(signal) << 8);
        ++tx;
      }
    }
    uint32_t stop = (~dma_channel_hw_addr(chan)->transfer_count) & ~1u;
    if (stop - pos >= 1024 || (pio0->fdebug & 1)) {
      fault = 8;
      break;
    }
    while (!fault && pos < stop && pos < length * 2) {
      int32_t v = int32_t(rx[pos & 1023]) >> 8;
      if (pos >= warm * 2 && rx[(pos + 1) & 1023] >> 16) {
        fault = 9;
        break;
      }
      pos += 2;
      unsigned mag = v < 0 ? -v : v;
      if (mag >= limit) {
        fault = 10;
        break;
      }
      if (pos > warm * 2 && pos < onset * 2 && prior != v)
        ++varying;
      prior = v;
      if (pos == 2 * (onset - 96) && varying < 100) {
        fault = 11;
        break;
      }
      if (mag > peak)
        peak = mag;
      part += v;
      if (++div == 6) {
        div = 0;
        const unsigned frame = pos / 2 - 1;
        const unsigned k = frame / block, slot = (frame % block) / 6;
        // Don't overwrite bytes still in the UART queue. Use a second buffer.
        static uint8_t samples[64];
        samples[slot] = encode(part / 6);
        part = 0;
        if (slot == 63) {
          if (outCount != packet) {
            fault = 12;
            break;
          }
          out[0] = k;
          out[1] = k >> 8;
          out[2] = peak >> 5;
          out[3] = peak >> 13;
          memcpy(out + 4, samples, 64);
          peak = 0;
          a = b = 0;
          for (int i = 0; i < 68; i++)
            sum(out[i], a, b);
          out[68] = a;
          out[69] = b;
          outCount = 0;
        }
      }
    }
  }
  const uint32_t elapsed = time_us_32() - start;
  silence();
  if (!fault && (elapsed + 600 < length / 48 * 1000 || elapsed > length / 48 * 1000 + 600))
    fault = 13;
  while (outCount < packet)
    uart_putc_raw(uart0, out[outCount++]);
  char msg[120];
  snprintf(msg, sizeof msg, "END %d %c %lu %lu %lu %lu %u", fault, role, pos / 2, elapsed, maxgap,
           framesOut, unsigned(highest));
  send(msg);
  memset(in, 0, sizeof in);
  memset(out, 0, sizeof out);
}

void reset() {
  watchdog_reboot(0, 0, 20);
  while (true)
    tight_loop_contents();
}
void command(const char *s) {
  char msg[96];
  if (!strcmp(s, "who")) {
    snprintf(msg, sizeof msg, "R20 idle %c %s %lu", role, r20_uid, clock_get_hz(clk_sys));
    return send(msg);
  }
  if (!strcmp(s, "return")) {
    send("BYE");
    uart_tx_wait_blocking(uart0);
    reset();
  }
  if (!strcmp(s, "meter"))
    return run(0, 0, true);
  if (!strcmp(s, "zero"))
    return run(0, 0, false);
  for (int i = 72; i >= 60; i -= 4) {
    snprintf(msg, sizeof msg, "tone-%d-%d", i, i);
    if (!strcmp(s, msg))
      return run(0, i, false);
  }
  for (int sec : {2, 10, 30, 45}) {
    snprintf(msg, sizeof msg, "play-%d-%d", sec, sec);
    if (!strcmp(s, msg))
      return run(sec, 0, false);
  }
  send("REJECT");
}
} // namespace

int main() {
  timer_hw->dbgpause = 0;
  set_sys_clock_khz(120000, true);
  for (unsigned pin = yd::id0; pin <= yd::id1; pin++) {
    gpio_init(pin);
    gpio_pull_up(pin);
  }
  busy_wait_ms(1);
  auto first = gpio_get_all();
  busy_wait_ms(1);
  auto code = yd::identify(first, gpio_get_all());
  role = yd::roles[code].name;
  if (!((role == 'A' && !memcmp(r20_uid, "5044187888936B1C", 17)) ||
        (role == 'B' && !memcmp(r20_uid, "50447350C057631C", 17))))
    reset();
  uart_init(uart0, 115200);
  gpio_pull_up(yd::uart_rx);
  gpio_set_function(yd::uart_tx, GPIO_FUNC_UART);
  gpio_set_function(yd::uart_rx, GPIO_FUNC_UART);
  lane = role == 'A' ? yd::d0 : yd::d1;
  for (unsigned pin = yd::d0; pin <= yd::d1; pin++) {
    gpio_init(pin);
    gpio_pull_down(pin);
  }
  gpio_put(lane, false);
  gpio_set_dir(lane, true);
  idle();
  pio_gpio_init(pio0, yd::mic_data);
  gpio_pull_down(yd::mic_data);
  chan = dma_claim_unused_channel(true);
  offset = pio_add_program(pio0, role == 'B' ? &capture_program : &duplex_program);
  watchdog_enable(150, false);
  char line[24];
  unsigned n = 0;
  uint32_t active = time_us_32();
  for (;;) {
    watchdog_update();
    if (time_us_32() - active > 90000000)
      reset();
    if (!uart_is_readable(uart0))
      continue;
    unsigned c = uart_getc(uart0);
    if (c == 255 || c == '!')
      n = 0;
    else if (c == '\n') {
      line[n] = 0;
      if (n)
        command(line);
      n = 0;
      active = time_us_32();
    } else if (n < sizeof(line) - 1)
      line[n++] = c;
  }
}
