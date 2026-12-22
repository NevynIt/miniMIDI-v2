// Platform definitions precede the R112 card and R135 adapters.
// clang-format off
#include "transport.inc"
#include "iso.h"
#include "disk.hpp"
#include "scan.hpp"
#include "player.hpp"
#include "card.hpp"
#include "interface.hpp"
// clang-format on
void disk::service() { live136::service(); }
static void command(const char *s) {
  if (!strcmp(s, "id"))
    say("R136 rev=2 uid=%s audio_oe=%u sd_oe=%u mhz=%lu", uid, outputs(18), outputs(10),
        clock_get_hz(clk_sys) / 1000000);
  else if (!strcmp(s, "BOOTSEL") || !strcmp(s, "bootsel")) {
    rack::stopCard();
    reset_usb_boot(0, 0);
  } else if (!strcmp(s, "tree")) {
    say("TREE configs=%u joins=%u sim=%lu apc=%lu host=%u audio_oe=%u sd_oe=%u", configs, joins,
        host.session(sim), host.session(Origin::Apc), host.hosting(), outputs(18), outputs(10));
  } else if (!strcmp(s, "start")) {
    say("START host=%u", host.hosting());
  } else if (!rack::command(s) && !live136::control(s) && !lib::command(s))
    say("ERR");
}
int main() {
  if (watchdog_enable_caused_reboot())
    reset_usb_boot(0, 0);
  set_sys_clock_khz(144000, true);
  setup(32, alphaID);
  init_packets();
  tusb_rhport_init_t dev{TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
  if (!tusb_init(0, &dev))
    reboot();
  start = time_us_32();
  host.begin(true);
  host.pc();
  multicore_launch_core1_with_stack(live136::music, live136::musicStack, sizeof live136::musicStack);
  disk::files.poll = live136::pump;
  bool tried = false;
  while (true) {
    if (!tried && !disk::drive && time_us_32() - start > 2000000 && tuh_msc_mounted(1) &&
        !live136::engine.panic) {
      tried = true;
      if (disk::mount()) {
        lib::scanUs = time_us_32();
        lib::scanning = lib::walker.begin();
      }
    }
    disk::service();
    live136::refill();
    if (!live136::engine.panic)
      lib::step();
    live136::browse();
    rack::idle();
    console();
    if (outputs(10) || outputs(18))
      reboot();
    watchdog_update();
  }
}
