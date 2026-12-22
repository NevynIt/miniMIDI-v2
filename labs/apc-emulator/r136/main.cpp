// Platform definitions precede the R112 card and R135 adapters.
// clang-format off
#include "transport.inc"
#include "iso.h"
#include "disk.hpp"
#include "scan.hpp"
#ifdef APC_R110
#include "../r110/show.hpp"
#endif
#include "player.hpp"
#include "card.hpp"
#include "interface.hpp"
// clang-format on
void disk::service() { live136::service(); }
static void command(const char *s) {
#ifdef APC_R110
  unsigned mode;
  if (numbers(s, "restart", mode) && mode <= 4 && !iso.mode && !rack::opened &&
      live136::engine.panic) {
    watchdog_hw->scratch[0] = travel::cookie + mode;
    watchdog_reboot(0, 0, 50);
    while (true)
      tight_loop_contents();
  }
#endif
  if (!strcmp(s, "id"))
#ifdef APC_R110
    say("R110 rev=6 uid=%s audio_oe=%u sd_oe=%u mhz=%lu", uid, outputs(18),
        outputs(10),
#else
    say("R136 rev=2 uid=%s audio_oe=%u sd_oe=%u mhz=%lu", uid, outputs(18),
        outputs(10),
#endif
        clock_get_hz(clk_sys) / 1000000);
  else if (!strcmp(s, "BOOTSEL") || !strcmp(s, "bootsel")) {
    rack::stopCard();
    reset_usb_boot(0, 0);
  } else if (!strcmp(s, "tree")) {
    say("TREE configs=%u joins=%u sim=%lu apc=%lu host=%u audio_oe=%u sd_oe=%u",
        configs, joins, host.session(sim), host.session(Origin::Apc),
        host.hosting(), outputs(18), outputs(10));
  } else if (!strcmp(s, "start")) {
    say("START host=%u", host.hosting());
#ifdef APC_R110
  } else if (travel::control(s)) {
    return;
#endif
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
#ifdef APC_R110
  travel::bootMode();
  travel::init();
  host.begin(travel::mode == 4 || (travel::mode & 2));
  // Give root enumeration the first pass before competing with OLED
  // redraws and rendering. Native USB stays serviced even with no hub.
  while (host.hosting() && !configs && time_us_32() - start < 550000) {
    host.poll();
    watchdog_update();
  }
#else
  host.begin(true);
#endif
  host.pc();
  multicore_launch_core1_with_stack(live136::music, live136::musicStack,
                                    sizeof live136::musicStack);
  disk::files.poll = live136::pump;
  bool tried = false;
  while (true) {
#ifdef APC_R110
    // A hub left powered with the host disabled can miss the first
    // control exchange. Retry the still-present root exactly once.
    // Never disturb a running enumeration, an addressed device or a disk.
    if (!travel::retry && host.hosting() && !configs && irq.fail >= 5 &&
        time_us_32() - start > 800000 && time_us_32() - start < 1600000 &&
        !tuh_connected(0) && hcd_port_connect_status(1)) {
      bool empty = true;
      for (unsigned i = 1; i < std::size(topology); i++)
        if (tuh_connected(i))
          empty = false;
      travel::retry = empty ? 1 : 2;
      if (empty) {
        hcd_device_close(1, 0);
        hcd_event_device_attach(1, false);
      }
    }
#endif
    if (host.hosting() && !tried && !disk::drive &&
        time_us_32() - start > 2000000 && tuh_msc_mounted(1) &&
        !live136::engine.panic) {
      tried = true;
      if (disk::mount()) {
#ifdef APC_R110
        travel::media();
#endif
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
#ifdef APC_R110
    rack::panelRequest();
#endif
    console();
    if (outputs(10) || outputs(18))
      reboot();
    watchdog_update();
  }
}
