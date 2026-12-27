#include "range.hpp"
#define _u(x) x##u
#include "hardware/regs/addressmap.h"
#include "hardware/regs/dma.h"

namespace v04 {
// Caller reserves an idle clean channel 0 exclusively, IRQ masked, SRAM
// endpoints.
static volatile unsigned &reg(unsigned offset) {
  return *reinterpret_cast<volatile unsigned *>(DMA_BASE + offset);
}
static unsigned status() { return reg(DMA_CH0_CTRL_TRIG_OFFSET); }
struct Dma {
  unsigned char *base;
  unsigned span, issued;
  bool free() const {
    return !(status() &
             (DMA_CH0_CTRL_TRIG_BUSY_BITS | DMA_CH0_CTRL_TRIG_AHB_ERROR_BITS));
  }
  template <class T> bool launch(T *data, std::uint64_t off, unsigned n) {
    if (n > 2048 || off > span || n > span - unsigned(off))
      return false;
    auto a = reinterpret_cast<unsigned>(base + unsigned(off));
    auto b = reinterpret_cast<unsigned>(data);
    constexpr bool drain = std::is_const_v<T>;
    issued = n;
    asm volatile("dmb" ::: "memory");
    reg(DMA_CH0_READ_ADDR_OFFSET) = drain ? b : a;
    reg(DMA_CH0_WRITE_ADDR_OFFSET) = drain ? a : b;
    reg(DMA_CH0_TRANS_COUNT_OFFSET) = n;
    reg(DMA_CH0_CTRL_TRIG_OFFSET) =
        DMA_CH0_CTRL_TRIG_EN_BITS | DMA_CH0_CTRL_TRIG_TREQ_SEL_BITS |
        DMA_CH0_CTRL_TRIG_INCR_READ_BITS | DMA_CH0_CTRL_TRIG_INCR_WRITE_BITS |
        DMA_CH0_CTRL_TRIG_IRQ_QUIET_BITS;
    return true;
  }
  bool retire(unsigned &n) {
    auto flags = status();
    if (flags & DMA_CH0_CTRL_TRIG_BUSY_BITS)
      return false;
    asm volatile("dmb" ::: "memory");
    n = (flags & DMA_CH0_CTRL_TRIG_AHB_ERROR_BITS) ||
                reg(DMA_CH0_TRANS_COUNT_OFFSET)
            ? 0
            : issued;
    return true;
  }
};
using Read = Port<Window<unsigned char, 64, 32, 3>, Dma>;
using Write = Port<Window<const unsigned char, 64, 32, 3>, Dma>;
extern "C" Status refill(Read &r) { return r.submit(); }
extern "C" Status drain(Write &r) { return r.submit(); }
extern "C" Status ready(Read &r) { return r.collect(); }
extern "C" Status drained(Write &r) { return r.collect(); }
} // namespace v04
#ifdef LAYOUT
unsigned char window_bytes[sizeof(v04::Window<unsigned char, 64, 32, 3>)];
unsigned char port_bytes[sizeof(v04::Read)];
unsigned char engine_bytes[sizeof(v04::Dma)];
#endif
