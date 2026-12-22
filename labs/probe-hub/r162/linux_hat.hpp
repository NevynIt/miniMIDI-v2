#pragma once
#include "panel.hpp"
#include <cerrno>
#include <fcntl.h>
#include <initializer_list>
#include <linux/gpio.h>
#include <linux/spi/spidev.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace hat {
class Linux {
  int outputs = -1, inputs = -1, spi = -1;
  int request(int chip, const Byte *pins, unsigned count, bool in) {
    gpio_v2_line_request req{};
    req.num_lines = count;
    for (unsigned k = 0; k < count; k++)
      req.offsets[k] = pins[k];
    std::memcpy(req.consumer, "miniMIDI HAT", 13);
    req.config.flags =
        in ? (GPIO_V2_LINE_FLAG_INPUT | GPIO_V2_LINE_FLAG_ACTIVE_LOW |
              GPIO_V2_LINE_FLAG_BIAS_PULL_UP)
           : GPIO_V2_LINE_FLAG_OUTPUT;
    if (!in) {
      req.config.num_attrs = 1;
      req.config.attrs[0].attr.id = GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES;
      req.config.attrs[0].mask = 7; // zero initially, BL off
    }
    return ioctl(chip, GPIO_V2_GET_LINE_IOCTL, &req) < 0 ? -1 : req.fd;
  }
  bool set(unsigned pin, bool high) {
    gpio_v2_line_values v{};
    v.mask = 1u << pin;
    v.bits = high ? v.mask : 0;
    return ioctl(outputs, GPIO_V2_LINE_SET_VALUES_IOCTL, &v) == 0;
  }

public:
  int error = 0;
  Linux() = default;
  Linux(const Linux &) = delete;
  ~Linux() { close(); }
  bool supports(Mode m, uint32_t reserved) const {
    if (m != Mode::LinuxStock && m != Mode::LinuxPcm)
      return false;
    // Linux spi0 also muxes MISO and normally reserves CE1.
    return !(((m == Mode::LinuxStock ? linuxStock : linuxPcm).mask() |
              (1u << 9) | (1u << 7)) &
             reserved);
  }
  bool open(Mode mode) {
    error = 0;
    if (configure(mode))
      return true;
    error = errno;
    return false;
  }

private:
  bool configure(Mode mode) {
    const Pins &p = mode == Mode::LinuxStock ? linuxStock : linuxPcm;
    int chip = ::open("/dev/gpiochip0", O_RDONLY | O_CLOEXEC);
    if (chip < 0)
      return false;
    inputs = request(chip, p.keys, 8, true);
    if (inputs >= 0)
      outputs = request(chip, p.out + 3, 3, false);
    ::close(chip);
    if (outputs < 0)
      return false;
    spi = ::open("/dev/spidev0.0", O_RDWR | O_CLOEXEC);
    Byte spiMode = SPI_MODE_0, bits = 8;
    uint32_t hz = 20000000;
    return spi >= 0 && !flock(spi, LOCK_EX | LOCK_NB) &&
           !ioctl(spi, SPI_IOC_WR_MODE, &spiMode) &&
           !ioctl(spi, SPI_IOC_WR_BITS_PER_WORD, &bits) &&
           !ioctl(spi, SPI_IOC_WR_MAX_SPEED_HZ, &hz);
  }

public:
  bool reset(bool high) { return set(1, high); }
  bool light(bool high) { return set(2, high); }
  bool read(Byte &keys) {
    gpio_v2_line_values v{};
    v.mask = 255;
    if (ioctl(inputs, GPIO_V2_LINE_GET_VALUES_IOCTL, &v))
      return false;
    keys = Byte(v.bits);
    return true;
  }
  bool command(Byte cmd, const Byte *payload, unsigned n) {
    return set(0, false) && ::write(spi, &cmd, 1) == 1 &&
           (!n || (set(0, true) && ::write(spi, payload, n) == ssize_t(n)));
  }
  void close() {
    if (outputs >= 0)
      light(false);
    for (int *fd : {&spi, &outputs, &inputs})
      if (*fd >= 0) {
        ::close(*fd);
        *fd = -1;
      }
  }
};
} // namespace hat
