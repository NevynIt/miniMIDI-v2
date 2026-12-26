#include "console.hpp"
#include "pico_hat.hpp"
#include "hardware/clocks.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "tusb.h"
using namespace pizero;
extern "C" const Byte snapshot[131072];
static Media media;
static mm164::Player player({nullptr, nullptr, nullptr, Media::store()});
static Rig rig(player);
static hat::Panel<hat::Pico> lcd;
static Console<hat::Pico> console{rig, media, lcd};
extern "C" __attribute__((noinline)) bool coldStart() {
  if (!rig.start()) return false;
  media.recover();
  if (media.withBank && (rig.io.enable(r163::Card) != r163::Code::Ok || !mountBank(rig.io))) {
    console.fault = "bank unavailable";
    return player.open(media.factory);
  }
  return media.boot(player, console.fault);
}
int main() {
  if (watchdog_enable_caused_reboot())
    reset_usb_boot(0, 0);
  set_sys_clock_khz(r163::board[R163_BOARD].mhz*1000, true);
  watchdog_enable(3500, true);
  media.factory =
      Media::Source::bytes(crossing_mmp, uintptr_t(crossing_end) - uintptr_t(crossing_mmp));
  rig.io.snapshot(snapshot, sizeof(snapshot) / 512);
  if (!coldStart()) reset_usb_boot(0,0);
  char line[80];
  unsigned pos = 0, steps = 0;
  uint32_t due = time_us_32();
  while (true) {
    watchdog_update();
    rig.io.poll(player.frame());
    r163::pollLink(rig.peer, player.frame());
    if (tud_cdc_available()) {
      int ch = tud_cdc_read_char();
      if (ch == 10 || ch == 13) {
        if (pos && pos < sizeof line) {
          line[pos] = 0;
          tud_cdc_write_str(console.run(line));
          tud_cdc_write_str("\r\n");
          tud_cdc_write_flush();
        }
        pos = 0;
      } else if (ch >= 32 && ch < 127 && pos < sizeof line)
        line[pos++] = ch;
    }
    uint32_t start = time_us_32();
    if (int32_t(start - due) < 0)
      continue;
    if (lcd.state == hat::Result::Ready && !(steps % 2))
      lcd.tick(rig.keys, player.frame(), to_ms_since_boot(get_absolute_time()), rig.screen());
    console.tick();
    if (!(steps % 4))
      rig.paint((steps / 4) & 1);
    ++steps;
    auto end = time_us_32();
    if (end - start > console.maxUs)
      console.maxUs = end - start;
    due += 1000;
    if (int32_t(end - due) > 0)
      ++console.late;
    if (int32_t(end - due) > 2000)
      due = end + 1000;
  }
}
