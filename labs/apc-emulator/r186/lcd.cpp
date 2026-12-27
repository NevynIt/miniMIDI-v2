#include "display.hpp"
#include "gpio.hpp"
#include "lcd_link.hpp"
#include <cerrno>
#include <cstdio>
#include <ctime>
#include <linux/spi/spidev.h>
#include <sys/file.h>
namespace {
using namespace hat;
unsigned now() {
  timespec t{};
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
void status(const char *s) {
  fprintf(stderr, "LCD %s\n", s);
  if (auto f = fopen("/run/mini-lcd/stage", "w")) {
    fprintf(f, "%s\n", s);
    fclose(f);
  }
}
struct Bus {
  int bl = -1, ctrl = -1, spi = -1;
  bool set(int fd, unsigned mask, bool on) {
    gpio_v2_line_values v{};
    v.mask = mask;
    v.bits = on ? mask : 0;
    return !ioctl(fd, GPIO_V2_LINE_SET_VALUES_IOCTL, &v);
  }
  bool light(bool on) { return set(bl, 1, on); }
  bool reset(bool on) { return set(ctrl, 2, on); }
  bool command(Byte c, const Byte *p, unsigned n) {
    return set(ctrl, 1, false) && write(spi, &c, 1) == 1 &&
           (!n || (set(ctrl, 1, true) && write(spi, p, n) == ssize_t(n)));
  }
  bool start() {
    auto pins = linuxStock.out;
    bl = lcd::claim(pins + 5, 1, false, true);
    if (bl < 0) {
      status("GPIO24 unavailable");
      return false;
    }
    status("backlight on");
    ctrl = lcd::claim(pins + 3, 2, false);
    if (ctrl < 0) {
      status("DC or RESET unavailable");
      return false;
    }
    spi = open("/dev/spidev0.0", O_RDWR | O_CLOEXEC);
    Byte mode = 0, bits = 8;
    unsigned hz = 20000000;
    if (spi < 0 || flock(spi, LOCK_EX | LOCK_NB) ||
        ioctl(spi, SPI_IOC_WR_MODE, &mode) ||
        ioctl(spi, SPI_IOC_WR_BITS_PER_WORD, &bits) ||
        ioctl(spi, SPI_IOC_WR_MAX_SPEED_HZ, &hz)) {
      status("SPI unavailable");
      return false;
    }
    return true;
  }
};
enum Stage { Test, Splash, Error, Live };
template <class B> bool paint(B &bus, Stage s) {
  Tile t{};
  for (int y = 0; y < 240; y += Tile::rows) {
    t.top = y;
    t.box(0, y, 240, Tile::rows, s == Test ? Tile::mint : Tile::ink);
    if (s != Test) {
      auto accent = s == Error ? Tile::rose : Tile::mint;
      for (int i = 0; i < 5; i++) {
        int h = 12 + 8 * (i <= 2 ? i : 4 - i);
        t.box(84 + 16 * i, 68 - h, 8, 2 * h, accent);
      }
      t.text(26, 112, "MINIMIDI", 4, Tile::paper);
      t.text(42, 172, s == Error ? "PLAYER ERROR" : "STARTING 1.5", 2, accent);
      if (s == Error)
        t.text(57, 208, "CHECK ZERO.TXT", 1, Tile::paper);
    }
    Byte x[] = {0, 0, 0, 239}, r[] = {0, Byte(y), 0, Byte(y + Tile::rows - 1)};
    if (!bus.command(0x2a, x, 4) || !bus.command(0x2b, r, 4) ||
        !bus.command(0x2c, t.rgb, sizeof t.rgb))
      return false;
  }
  return true;
}
template <class B> bool boot(B &b) {
  Display<B> d;
  while (d.phase < 5) {
    if (!d.poll(b, now(), {}))
      return false;
    usleep(5000);
  }
  if (!paint(b, Test))
    return false;
  status("solid mint sent");
  usleep(420000);
  return paint(b, Splash);
}
template <class B> int run(B &b, int fd) {
  if (!boot(b))
    return 1;
  status("splash sent");
  close(creat(lcd::ready, 0600));
  Stage stage = Splash;
  unsigned last = now();
  Display<B> d;
  d.phase = 5;
  lcd::Frame frame{};
  for (;;) {
    lcd::Frame update{};
    ssize_t n = recv(fd, &update, sizeof update, MSG_DONTWAIT);
    if (n == sizeof update) {
      last = now();
      if (stage != Live || frame.buttons != update.buttons) {
        status(update.buttons ? "live" : "live, buttons unavailable");
        stage = Live;
      }
      frame = update;
      if (!frame.buttons)
        strcpy(frame.view.state.message, "BUTTONS OFFLINE");
    } else if (n < 0 && errno != EAGAIN && errno != EINTR)
      return 1;
    if (stage != Error && now() - last > (stage == Splash ? 12000u : 3000u)) {
      if (!paint(b, Error))
        return 1;
      status("player timeout");
      stage = Error;
      d.valid = false;
      d.row = 0;
    }
    if (stage == Live) {
      do {
        if (!d.poll(b, now(), frame.view))
          return 1;
      } while (d.row);
    }
    usleep(10000);
  }
}
} // namespace
#ifndef LCD_TEST
int main() {
  unlink(lcd::ready);
  Bus b;
  if (b.start()) {
    int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    unlink(lcd::address.sun_path);
    if (fd >= 0 && !bind(fd, reinterpret_cast<const sockaddr *>(&lcd::address),
                         sizeof lcd::address))
      run(b, fd);
    status("display or frame transport failed");
  }
  unlink(lcd::ready);
  // Driver unavailable: two short backlight dips before systemd retries.
  if (b.bl >= 0)
    for (int i = 0; i < 2; i++) {
      usleep(250000);
      b.light(false);
      usleep(140000);
      b.light(true);
    }
  return 1;
}
#endif
