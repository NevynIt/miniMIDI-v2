// Run actual Linux and SDK adapters with their low-level calls intercepted.
// There is no pass-through to a device even when checks fail.
#ifndef HAT_MOCK_CALLS
#error Run with verify.sh or cross.sh to intercept all device calls.
#endif
#include "linux_hat.hpp"
#include "pico_hat.hpp"
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstring>
using namespace hat;

static bool pcmMode = false, deny = false, spiFault = false, lit = false,
            noChip = false;
static unsigned io = 0, opens = 0, handles = 0, noteOns = 0, noteOffs = 0,
                pixelWrites = 0;
static Byte keys = 0, reg = 0, dc = 0, cmd = 0;
static bool send(void *, Action a) {
  if (a.kind == Midi) {
    if (a.a == 144)
      ++noteOns;
    else {
      assert(a.a == 128);
      ++noteOffs;
    }
  }
  return true;
}
static void data(const Byte *p, unsigned n) {
  if (!dc) {
    assert(n == 1);
    cmd = *p;
  } else if (cmd == 0x2c) {
    assert(n == 1920);
    ++pixelWrites;
  } else
    assert(n == 1 || n == 4);
}
extern "C" {
int __wrap_open(const char *path, int, ...) {
  ++opens;
  ++handles;
  if (!std::strcmp(path, "/dev/gpiochip0"))
    return 11;
  assert(!std::strcmp(path, "/dev/spidev0.0"));
  return 12;
}
int __wrap_flock(int fd, int) {
  assert(fd == 12);
  return 0;
}
int __wrap_close(int fd) {
  assert(fd >= 11 && fd <= 14 && handles);
  --handles;
  return 0;
}
ssize_t __wrap_write(int fd, const void *p, size_t n) {
  assert(fd == 12);
  if (spiFault)
    return -1;
  data(static_cast<const Byte *>(p), n);
  return n;
}
int __wrap_ioctl(int fd, unsigned long op, ...) {
  va_list ap;
  va_start(ap, op);
  if (op == GPIO_V2_GET_LINE_IOCTL) {
    assert(fd == 11);
    auto &r = *va_arg(ap, gpio_v2_line_request *);
    va_end(ap);
    if (deny)
      return -1;
    if (r.num_lines == 8) {
      const int expected[] = {pcmMode ? 23 : 21,
                              pcmMode ? 22 : 20,
                              16,
                              6,
                              pcmMode ? 17 : 19,
                              5,
                              26,
                              13};
      for (unsigned i = 0; i < 8; i++)
        assert(r.offsets[i] == unsigned(expected[i]));
      assert(r.config.flags & GPIO_V2_LINE_FLAG_ACTIVE_LOW);
      assert(r.config.flags & GPIO_V2_LINE_FLAG_BIAS_PULL_UP);
      r.fd = 13;
    } else {
      assert(r.num_lines == 3 && r.offsets[0] == 25 && r.offsets[1] == 27 &&
             r.offsets[2] == 24);
      r.fd = 14;
    }
    ++handles;
    return 0;
  }
  if (fd == 12) {
    if (op == SPI_IOC_WR_MAX_SPEED_HZ)
      assert(*va_arg(ap, uint32_t *) == 20000000);
    else if (op == SPI_IOC_WR_BITS_PER_WORD)
      assert(*va_arg(ap, Byte *) == 8);
    else
      assert(op == SPI_IOC_WR_MODE && *va_arg(ap, Byte *) == 0);
  } else {
    auto &v = *va_arg(ap, gpio_v2_line_values *);
    if (fd == 13) {
      assert(op == GPIO_V2_LINE_GET_VALUES_IOCTL && v.mask == 255);
      v.bits = keys;
    } else {
      assert(fd == 14 && op == GPIO_V2_LINE_SET_VALUES_IOCTL);
      if (v.mask == 1)
        dc = v.bits;
      if (v.mask == 4)
        lit = v.bits;
    }
  }
  va_end(ap);
  return 0;
}
}
void gpio_put(unsigned pin, bool v) {
  if (pin == 12)
    dc = v;
  if (pin == 14)
    lit = v;
}
void gpio_init(unsigned pin) { io |= 1u << pin; }
void gpio_set_function(unsigned pin, int fn) {
  if (fn == GPIO_FUNC_SPI)
    assert(pin == 10 || pin == 11);
  else
    assert(fn == GPIO_FUNC_I2C && (pin == 4 || pin == 5));
  gpio_init(pin);
}
void gpio_deinit(unsigned pin) { io &= ~(1u << pin); }
int i2c_write_timeout_us(int port, int addr, const Byte *p, int n, bool nostop,
                         int) {
  assert(port == i2c0 && addr == 0x20 && nostop == (n == 1));
  reg = p[0];
  if (n == 2)
    assert((reg == 1 && !p[1]) || ((reg == 0 || reg == 6) && p[1] == 255));
  return noChip ? -1 : n;
}
int i2c_read_timeout_us(int port, int addr, Byte *p, int n, bool, int) {
  assert(port == i2c0 && addr == 0x20 && n == 1 && (reg == 6 || reg == 9));
  *p = reg == 6 ? 255 : Byte(~keys);
  return n;
}
int spi_write_blocking(int port, const Byte *p, unsigned n) {
  assert(port == spi1);
  if (spiFault)
    return -1;
  data(p, n);
  return n;
}
template <class Driver> void run(Mode m, uint32_t allowed, uint32_t bad) {
  Panel<Driver> panel;
  State applied;
  applied.sound = true;
  Surface s(48000, send, nullptr);
  auto before = opens;
  assert(panel.start(Mode::Off) == Result::Headless);
  assert(panel.start(m, bad) == Result::Conflict);
  assert(opens == before && !io);
  noChip = deny = true;
  assert(panel.start(m, allowed) == Result::Unavailable);
  assert(!handles && !io && !lit);
  noChip = deny = false;
  assert(panel.start(m, allowed) == Result::Ready);
  auto on = noteOns, off = noteOffs, writes = pixelWrites;
  keys = 0;
  for (unsigned t = 0; t < 620; t++)
    panel.tick(s, t * 48, t, applied);
  assert(lit && pixelWrites - writes == 60);
  keys = Center;
  for (unsigned t = 620; t < 635; t++)
    panel.tick(s, t * 48, t, applied);
  assert(noteOns == on + 1 && noteOffs == off);
  spiFault = true;
  assert(panel.tick(s, 635 * 48, 635, applied) == Result::Failed);
  assert(noteOffs == off + 1 && !lit && !io && !handles);
  spiFault = false;
  printf("mode=%d startup, conflict, unavailable, pixels, key, SPI failure and "
         "cleanup passed\n",
         int(m));
}
int main() {
  run<Linux>(Mode::LinuxStock, 0, pcm);
  pcmMode = true;
  run<Linux>(Mode::LinuxPcm, pcm, 1u << 23);
  run<Pico>(Mode::RpExpander, j2 | sd | hdmi | 3u, bus);
  assert(!Pico{}.supports(Mode::LinuxStock, 0));
  assert(!Linux{}.supports(Mode::RpExpander, 0));
}
