#include "console.hpp"
#include "export.hpp"
#include "hardware/clocks.h"
#include "hardware/watchdog.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "snapshot.hpp"
#include "tusb.h"
using namespace crossing;
const uint8_t bytes[] = {
#include "data.inc"
};
static constexpr auto driveImage = guide();
static Takes takes;
static Engine player({nullptr, nullptr, nullptr, takes.store()});
static Rig rig(player);
static Console control(rig);
// Separate musical entry points from peripheral startup for image replay.
extern "C" __attribute__((noinline)) bool openSong() {
  return player.open(mm161::Source::bytes(bytes, sizeof bytes)) &&
         rig.prepare();
}
extern "C" __attribute__((noinline)) const int16_t *nextBlock() {
  auto before = player.frame();
  rig.render(48);
  if (player.frame() != before + 48) {
    rig.panic();
    return nullptr;
  }
  return rig.block;
}
extern "C" __attribute__((noinline)) const char *action(const char *text) {
  return control.command(text);
}
static bool sendBytes(const void *src, unsigned n) {
  auto data = static_cast<const Byte *>(src);
  auto until = make_timeout_time_ms(250);
  while (n) {
    if (!tud_cdc_connected() || time_reached(until))
      return false;
    unsigned amount = tud_cdc_write(data, n);
    data += amount;
    n -= amount;
    tud_cdc_write_flush();
    if (n)
      tud_task_ext(0, false);
  }
  return true;
}
static void dispatch(char *s) {
  char id[17], message[96];
  const char *reply;
  if (!strcmp(s, "id")) {
    pico_get_unique_board_id_string(id, sizeof id);
    snprintf(message, sizeof message, "%s %s Crossing v1", board[profile].name,
             id);
    reply = message;
  } else if (!strcmp(s, "save")) {
    if (player.enabled || player.tape.active() ||
        player.song.transport().playing || player.graph.held() ||
        player.rack.demand().voices)
      reply = "stop, release and mute first";
    else {
      Export transfer{sendBytes};
      if (!sendBytes("MM166\n", 6))
        return;
      reply = transfer.save(player) ? "saved" : "failed";
    }
  } else
    reply = action(s);
  tud_cdc_write_str(reply);
  tud_cdc_write_str("\r\n");
  tud_cdc_write_flush();
}
int main() {
  if (watchdog_enable_caused_reboot())
    reset_usb_boot(0, 0);
  set_sys_clock_khz(board[profile].mhz * 1000, true);
  watchdog_enable(3500, true);
  rig.io.snapshot(driveImage.data(), driveImage.size() / 512);
  if (!openSong() || !rig.io.start())
    reset_usb_boot(0, 0);
  char line[96];
  unsigned pos = 0;
  uint32_t due = time_us_32();
  Frame paintAt = 0;
  for (;;) {
    watchdog_update();
    rig.poll();
    if (tud_cdc_available()) {
      int ch = tud_cdc_read_char();
      if (ch == 10 || ch == 13) {
        if (pos && pos < sizeof line) {
          line[pos] = 0;
          dispatch(line);
        }
        pos = 0;
      } else if (ch >= 32 && ch < 127 && pos < sizeof line)
        line[pos++] = ch;
    }
    if (int32_t(time_us_32() - due) >= 0) {
      nextBlock();
      due += 1000;
      if (int32_t(time_us_32() - due) > 2000) {
        ++rig.late;
        due = time_us_32() + 1000;
      }
    }
    if (player.frame() >= paintAt) {
      rig.paint(0);
      rig.paint(1);
      paintAt = player.frame() + 1200;
    }
  }
}
