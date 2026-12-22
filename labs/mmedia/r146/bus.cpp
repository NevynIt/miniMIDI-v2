// PiZero two-board link. All setup, DMA allocation and teardown on core 0.
// Core 1 only sees committed buffers. Never route the received mix back out.
#include "api.hpp"
#include "engine.hpp"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/sync.h"
#include "link.pio.h"
#include "pico/i2c_slave.h"
#include "r9.pio.h"
#include "tusb.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace pi {
namespace {
constexpr unsigned addr = 0x36, arena = 10240 + 4095;

enum Mode { local, base, follower };
Mode mode;
bool armed, driving, isolated;
std::atomic<unsigned> live{};
unsigned until, beat, progress, last;
volatile unsigned ack, heard, nonce;
uint8_t rx[4], pos;
const char *why = "local";
uint8_t *memory;
uint32_t *rings[4];
unsigned txOffset, rxOffset, stOffset;
std::atomic<int16_t *> scope{};
std::atomic<unsigned> peak{};
const pio_program_t *txCode;
void respond(const char *line) {
  tud_cdc_write_str(line);
  tud_cdc_write_char('\n');
}
void idlePin(unsigned gp) {
  gpio_set_dir(gp, GPIO_IN);
  gpio_set_function(gp, GPIO_FUNC_SIO);
  gpio_disable_pulls(gp);
}
bool decode(const uint8_t *v) {
  if (v[0] != 0x46 || !v[2] || (v[1] ^ v[2] ^ 0xa5) != v[3])
    return false;
  if (v[1] == 1 && !driving) {
    nonce = v[2];
    ack = 1;
  } else if (v[1] == 2 && nonce == v[2] && ack) {
    ack = 2;
  } else
    return false;
  heard = time_us_32();
  return true;
}
void slave(i2c_inst_t *i, i2c_slave_event_t event) {
  switch (event) {
  case I2C_SLAVE_RECEIVE: {
    uint8_t b = i2c_read_byte_raw(i);
    if (pos < 4)
      rx[pos++] = b;
    else
      pos = 5;
    break;
  }
  case I2C_SLAVE_FINISH:
    if (pos == 4 && !decode(rx))
      ack = 0;
    pos = 0;
    break;
  case I2C_SLAVE_REQUEST:
    i2c_write_byte_raw(i, ack ? uint8_t(nonce ^ ack ^ 0xb6) : 0);
    break;
  }
}
bool exchange(unsigned step, bool simulate = false) {
  uint8_t v[] = {0x46, uint8_t(step), uint8_t(nonce),
                 uint8_t(step ^ nonce ^ 0xa5)},
          r{};
  if (simulate)
    return decode(v) && ack == step;
  return i2c_write_timeout_us(i2c0, addr, v, 4, false, 900) == 4 &&
         i2c_read_timeout_us(i2c0, addr, &r, 1, false, 700) == 1 &&
         r == (nonce ^ step ^ 0xb6);
}
void dmaSetup(unsigned ch, PIO io, int sm, bool send, unsigned bits,
              unsigned count) {
  auto c = dma_channel_get_default_config(ch);
  channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
  channel_config_set_read_increment(&c, send);
  channel_config_set_write_increment(&c, !send);
  channel_config_set_ring(&c, !send, bits);
  channel_config_set_dreq(&c, pio_get_dreq(io, sm, send));
  if (send)
    dma_channel_configure(ch, &c, &io->txf[sm], rings[ch], count, false);
  else
    dma_channel_configure(ch, &c, rings[ch], &io->rxf[sm], count, false);
}
bool reserve() {
  if (available() < arena + 4096 || !(memory = (uint8_t *)calloc(1, arena)))
    return false;
  rings[0] = (uint32_t *)((uintptr_t(memory) + 4095u) & ~4095u);
  rings[1] = rings[0] + 1024;
  rings[2] = rings[1] + 1024;
  rings[3] = rings[2] + 256;
  return true;
}
void release() {
  free(memory);
  memory = nullptr;
}
void stop(const char *reason) {
  if (driving) {
    live.store(0);
    if (!isolated)
      for (unsigned i = 8; i <= 15; i++)
        idlePin(i);
    pio_set_sm_mask_enabled(pio0, 3, false);
    pio_sm_set_enabled(pio1, 0, false);
    for (unsigned c = 0; c < 4; c++) {
      dma_channel_abort(c);
      dma_channel_unclaim(c);
    }
    pio_remove_program(pio0, txCode, txOffset);
    pio_remove_program(pio0, &r9_listen_program, rxOffset);
    pio_remove_program(pio1, &stereo_program, stOffset);
    pio_sm_unclaim(pio0, 0);
    pio_sm_unclaim(pio0, 1);
    pio_sm_unclaim(pio1, 0);
    if (isolated)
      armed = false;
    isolated = false;
    driving = false;
  }
  if (armed && !isolated) {
    if (mode == follower)
      i2c_slave_deinit(i2c0);
    i2c_deinit(i2c0);
    idlePin(4);
    idlePin(5);
    armed = false;
  }
  // Park before returning buffers visible to the other core.
  if (memory && parkAudio(true)) {
    release();
    parkAudio(false);
  }
  mode = local;
  why = reason;
}
bool resources() {
  for (int i = 0; i < 4; i++)
    if (dma_channel_is_claimed(i))
      return false;
  return !pio_sm_is_claimed(pio0, 0) && !pio_sm_is_claimed(pio0, 1) &&
         !pio_sm_is_claimed(pio1, 0) &&
         pio_can_add_program(pio1, &stereo_program) && pio0->ctrl == 0 &&
         pio1->ctrl == 0;
}
void start(bool dry = false) {
  isolated = dry;
  const bool lead = mode == base;
  unsigned tx = lead ? 10 : 11, rd = lead ? 11 : 10;
  txCode = lead ? &r9_lead_program : &r9_follow_program;
  pio_claim_sm_mask(pio0, 3);
  pio_sm_claim(pio1, 0);
  dma_claim_mask(15);
  txOffset = pio_add_program(pio0, txCode);
  rxOffset = pio_add_program(pio0, &r9_listen_program);
  stOffset = pio_add_program(pio1, &stereo_program);
  auto a = lead ? r9_lead_program_get_default_config(txOffset)
                : r9_follow_program_get_default_config(txOffset);
  sm_config_set_out_shift(&a, false, true, 32);
  sm_config_set_out_pins(&a, tx, 1);
  sm_config_set_set_pins(&a, tx, 1);
  sm_config_set_fifo_join(&a, PIO_FIFO_JOIN_TX);
  if (lead) {
    sm_config_set_sideset_pins(&a, 8);
    sm_config_set_clkdiv(&a, clock_get_hz(clk_sys) / 24576000.f);
  }
  pio_sm_init(pio0, 0, txOffset, &a);
  if (lead) {
    pio_sm_put(pio0, 0, 254);
    pio_sm_exec(pio0, 0, pio_encode_out(pio_y, 32));
  }
  auto b = r9_listen_program_get_default_config(rxOffset);
  sm_config_set_in_pins(&b, rd);
  sm_config_set_in_shift(&b, false, true, 32);
  sm_config_set_fifo_join(&b, PIO_FIFO_JOIN_RX);
  pio_sm_init(pio0, 1, rxOffset, &b);
  auto c = stereo_program_get_default_config(stOffset);
  sm_config_set_out_pins(&c, 14, 1);
  sm_config_set_in_pins(&c, 15);
  sm_config_set_sideset_pins(&c, 12);
  sm_config_set_in_shift(&c, false, true, 32);
  sm_config_set_out_shift(&c, false, true, 32);
  pio_sm_init(pio1, 0, stOffset, &c);
  unsigned pins = lead ? 0x700 : 0;
  pio_sm_set_pins_with_mask(pio0, 0, 0, 0xf00);
  pio_sm_set_pindirs_with_mask(pio0, 0, pins, 0xf00);
  pio_sm_set_pins_with_mask(pio1, 0, 0, 0xf000);
  pio_sm_set_pindirs_with_mask(pio1, 0, 0x7000, 0xf000);
  if (!dry) {
    gpio_pull_down(rd);
    gpio_pull_down(15);
    for (unsigned gp = 8; gp < 16; gp++)
      pio_gpio_init(gp < 12 ? pio0 : pio1, gp);
  }
  dmaSetup(0, pio0, 0, true, 12, UINT32_MAX);
  dmaSetup(1, pio0, 1, false, 12, UINT32_MAX);
  dmaSetup(2, pio1, 0, true, 10, UINT32_MAX);
  dmaSetup(3, pio1, 0, false, 10, UINT32_MAX);
  dma_start_channel_mask(15);
  pio_sm_set_enabled(pio1, 0, true);
  pio_sm_set_enabled(pio0, 1, true);
  pio_sm_set_enabled(pio0, 0, true);
  driving = true;
  if (!dry)
    live.store(1);
  why = "peer";
  last = 0;
  beat = progress = time_us_32();
}
// Absolute channel assignments are exclusive in this build. None of the
// test programs change the pin mux. The full link also runs disconnected.
bool witness(bool reverse) {
  PIO io = reverse ? pio1 : pio0;
  unsigned offset = pio_add_program(io, &witness_program);
  auto cfg = witness_program_get_default_config(offset);
  sm_config_set_out_shift(&cfg, false, true, 32);
  sm_config_set_in_shift(&cfg, false, true, 32);
  pio_sm_claim(io, 0);
  pio_sm_init(io, 0, offset, &cfg);
  dma_claim_mask(3);
  for (unsigned i = 0; i < 1024; i++)
    rings[0][i] = (reverse ? ~i : i) * 0x1020305u;
  dmaSetup(0, io, 0, true, 12, 1024);
  dmaSetup(1, io, 0, false, 12, 1024);
  dma_start_channel_mask(3);
  pio_sm_set_enabled(io, 0, true);
  auto t = time_us_32();
  while (dma_channel_is_busy(1) && time_us_32() - t < 5000)
    tight_loop_contents();
  pio_sm_set_enabled(io, 0, false);
  bool ok = !dma_channel_is_busy(1) && !memcmp(rings[0], rings[1], 4096);
  // Remove the clock while DMA expects another frame.
  dmaSetup(1, io, 0, false, 12, 8);
  dma_channel_start(1);
  busy_wait_us(60);
  ok = ok && dma_channel_is_busy(1) && dma_hw->ch[1].transfer_count == 8;
  dma_channel_abort(0);
  dma_channel_abort(1);
  dma_channel_unclaim(0);
  dma_channel_unclaim(1);
  pio_sm_unclaim(io, 0);
  pio_remove_program(io, &witness_program, offset);
  return ok;
}
} // namespace
bool occupied() { return mode != local; }
bool busActive() { return live.load() || scope.load(); }
void busStop() {
  stop("local");
  if (scope.load() && parkAudio(true)) {
    free(scope.load());
    scope.store(nullptr);
    parkAudio(false);
  }
}
void busPoll() {
  if (!armed)
    return;
  auto t = time_us_32();
  if (!driving) {
    if (mode == follower && ack == 2)
      start();
    else if (int32_t(t - until) > 0)
      stop("no-peer");
    return;
  }
  unsigned count = dma_hw->ch[1].transfer_count;
  if (count != last) {
    last = count;
    progress = t;
  }
  if (!count || t - progress > 3500 || !dma_channel_is_busy(3)) {
    stop("clock-lost");
    return;
  }
  if (mode == follower) {
    if (!ack || t - heard > 250000)
      stop("heartbeat");
  } else if (t - beat > 75000) {
    beat = t;
    if (!exchange(2))
      stop("heartbeat");
  }
}
__attribute__((section(".time_critical.bus146"))) void route(void *data) {
  auto f = static_cast<engine::Frame *>(data);
  if (auto s = scope.load()) {
    unsigned m = 0;
    for (unsigned j = 0; j < 64; j++)
      for (unsigned k = 0; k < 2; k++) {
        auto v = f[j].sample[k];
        s[2 * j + k] = v;
        m = std::max(m, unsigned(abs(int(v))));
      }
    peak.store(m);
  }
  if (!live.load())
    return;
  // Service the half opposite the DMA cursor, never echo a peer's return.
  unsigned half = ((~dma_hw->ch[0].transfer_count) >> 9 ^ 1) & 1;
  for (unsigned i = 0; i < 64; i++) {
    unsigned j = i + half * 64;
    auto &s = f[i].sample;
    rings[0][8 * j + 1] = uint32_t(uint16_t(s[0])) << 16 | uint16_t(s[1]);
    auto pair = rings[1][8 * j + 1];
    for (unsigned k = 0; k < 2; k++) {
      rings[2][2 * j + k] = uint32_t(uint16_t(s[k])) << 15;
      int ext = int16_t(pair >> (16 - 16 * k));
      int localIn = int16_t(rings[3][2 * j + k] >> 15);
      s[k] = std::clamp(s[k] + ext / 2 + localIn / 2, -32768, 32767);
    }
  }
}
bool busCommand(const char *s) {
  if (!strcmp(s, "scope on")) {
    if (!scope.load() && available() > 4352)
      scope.store((int16_t *)calloc(128, 2));
    respond(scope.load() ? "OK" : "ERR memory");
    return true;
  }
  if (!strcmp(s, "scope off")) {
    if (scope.load() && parkAudio(true)) {
      free(scope.load());
      scope.store(nullptr);
      parkAudio(false);
    }
    respond(scope.load() ? "ERR busy" : "OK");
    return true;
  }
  if (!strcmp(s, "bus")) {
    char line[160];
    snprintf(line, sizeof line,
             "role=%s lease=%u peer=%u state=%s scope=%u peak=%u",
             mode == base       ? "base"
             : mode == follower ? "follower"
                                : "local",
             memory ? arena : 0, driving, why, scope.load() ? 256 : 0,
             scope.load() ? peak.load() : 0);
    respond(line);
    return true;
  }
  if (strncmp(s, "role ", 5))
    return false;
  s += 5;
  if (!strcmp(s, "off")) {
    stop("local");
    respond("OK");
    return true;
  }
  if (!strcmp(s, "connect")) {
    if (mode == local || armed || !resources()) {
      respond("ERR choose role");
      return true;
    }
    i2c_init(i2c0, 400000);
    for (int gp : {4, 5}) {
      gpio_disable_pulls(gp);
      gpio_set_function(gp, GPIO_FUNC_I2C);
    }
    ack = 0;
    pos = 0;
    armed = true;
    until = time_us_32() + 3000000;
    if (mode == follower) {
      i2c_slave_init(i2c0, addr, slave);
      why = "wait";
      respond("OK waiting");
    } else {
      nonce = (time_us_32() % 255) + 1;
      if (exchange(1) && exchange(2)) {
        start();
        respond("OK peer");
      } else {
        stop("no-peer");
        respond("ERR no peer");
      }
    }
    return true;
  }
  bool test = !strncmp(s, "test ", 5);
  if (test)
    s += 5;
  Mode choice = !strcmp(s, "base")       ? base
                : !strcmp(s, "follower") ? follower
                                         : local;
  if (!choice || hostActive() || armed || memory || !resources()) {
    respond("ERR role conflict");
    return true;
  }
  if (!reserve()) {
    respond("ERR memory");
    return true;
  }
  mode = choice;
  why = "selected";
  if (!test) {
    respond("OK pins released");
    return true;
  }
  ack = 0;
  nonce = 49;
  bool ok = !exchange(2, true) && exchange(1, true) && exchange(2, true) &&
            witness(choice == follower);
  // Run the real PIO programs without connecting them to GPIO. The
  // base shifter should consume 384 words/ms plus the initial FIFO fill.
  unsigned words = 0;
  if (ok) {
    start(true);
    busy_wait_us(1000);
    words = ~dma_hw->ch[0].transfer_count;
    if (choice == base)
      ok = words >= 370 && words <= 440;
    pio_set_sm_mask_enabled(pio0, 3, false);
    pio_sm_set_enabled(pio1, 0, false);
    last = dma_hw->ch[1].transfer_count;
    progress = time_us_32() - 3600;
    armed = true;
    busPoll();
    ok = ok && !driving && !strcmp(why, "clock-lost");
  } else
    release();
  mode = local;
  why = ok ? "test-clock-lost" : "test-failed";
  char result[96];
  snprintf(result, sizeof result,
           "%s mock handshake PIO 1024 tx=%u stopped local", ok ? "OK" : "ERR",
           words);
  respond(result);
  return true;
}
} // namespace pi
