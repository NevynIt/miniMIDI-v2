#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "link.pio.h"
#include "peer.hpp"
#include "pico/i2c_slave.h"
#include "r9.pio.h"
#include <atomic>
namespace r163 {
namespace {
const pio_program_t *txCode;
#include "link.inc"
alignas(4096) uint32_t storage[2560];
uint32_t serviced[4];
Peer *current;
bool freeBank(PIO io) {
  pio_program_t half{};
  half.origin = -1;
  half.length = 16;
  for (unsigned i = 0; i < 4; i++)
    if (pio_sm_is_claimed(io, i))
      return false;
  return pio_can_add_program_at_offset(io, &half, 0) &&
         pio_can_add_program_at_offset(io, &half, 16);
}
} // namespace
Code startLink(Peer &p, bool lead) {
  if (current || !resources() || !freeBank(pio0) || !freeBank(pio1) ||
      clock_get_hz(clk_sys) != 120000000)
    return Code::Conflict;
  auto result = p.claim();
  if (result != Code::Ok)
    return result;
  current = &p;
  memset(storage, 0, sizeof storage);
  memset(serviced, 0, sizeof serviced);
  rings[0] = storage;
  rings[1] = storage + 1024;
  rings[2] = storage + 2048;
  rings[3] = storage + 2304;
  mode = lead ? base : follower;
  i2c_init(i2c0, 400000);
  for (int gp : {4, 5}) {
    gpio_disable_pulls(gp);
    gpio_set_function(gp, GPIO_FUNC_I2C);
  }
  ack = 0;
  pos = 0;
  armed = true;
  until = time_us_32() + 3000000;
  if (!lead)
    i2c_slave_init(i2c0, addr, slave);
  else {
    nonce = time_us_32() % 255 + 1;
    if (!exchange(1) || !exchange(2)) {
      stopLink(p, 0);
      return Code::Absent;
    }
    start();
  }
  return Code::Ok;
}
void stopLink(Peer &p, Frame f) {
  if (current == &p) {
    stop("off");
    p.disconnect(f);
    current = nullptr;
  }
}
void pollLink(Peer &p, Frame f) {
  if (current != &p)
    return;
  busPoll();
  if (mode == local || p.graph.muted()) {
    stopLink(p, f);
    return;
  }
  if (!driving)
    return;
  if (!p.port[0].generation && p.connect(f) != Code::Ok) {
    stopLink(p, f);
    return;
  }
  for (unsigned i = 0; i < 4; i++) {
    const unsigned shift = i < 2 ? 9 : 7;
    const uint32_t done = ~dma_hw->ch[i].transfer_count;
    const unsigned half = done >> shift;
    if (half == serviced[i])
      continue;
    // Stop before writing near the active half, or if service fell a half
    // behind.
    if (half - serviced[i] > 1 ||
        ((done & ((1u << shift) - 1)) >> (shift - 6)) >= 56) {
      ++p.gaps;
      stopLink(p, f);
      return;
    }
    p.service(i, rings[i] + (((half - 1) & 1) << shift), i >= 2, i & 1);
    serviced[i] = half;
  }
}
} // namespace r163
