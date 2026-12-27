#pragma once
#include "pins.hpp"
#include <cstring>
#include <fcntl.h>
#include <linux/gpio.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace lcd {
inline int claim(const hat::Byte *pins, unsigned count, bool input,
                 bool high = false) {
  int chip = open("/dev/gpiochip0", O_RDONLY | O_CLOEXEC);
  if (chip < 0)
    return -1;
  gpio_v2_line_request req{};
  req.num_lines = count;
  strcpy(req.consumer, "miniMIDI");
  for (unsigned i = 0; i < count; i++)
    req.offsets[i] = pins[i];
  req.config.flags =
      input ? (GPIO_V2_LINE_FLAG_INPUT | GPIO_V2_LINE_FLAG_ACTIVE_LOW |
               GPIO_V2_LINE_FLAG_BIAS_PULL_UP)
            : GPIO_V2_LINE_FLAG_OUTPUT;
  if (high) {
    req.config.num_attrs = 1;
    auto &a = req.config.attrs[0];
    a.attr.id = GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES;
    a.mask = a.attr.values = 1;
  }
  int result = ioctl(chip, GPIO_V2_GET_LINE_IOCTL, &req);
  close(chip);
  return result < 0 ? -1 : req.fd;
}
struct Buttons {
  int fd = -1;
  bool read(hat::Byte &mask, bool retry) {
    if (fd < 0 && retry)
      fd = claim(hat::linuxStock.keys, 8, true);
    if (fd < 0)
      return false;
    gpio_v2_line_values values{};
    values.mask = 255;
    if (ioctl(fd, GPIO_V2_LINE_GET_VALUES_IOCTL, &values)) {
      close(fd);
      fd = -1;
      return false;
    }
    mask = values.bits;
    return true;
  }
};
} // namespace lcd
