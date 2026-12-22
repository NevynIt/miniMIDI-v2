// Fixed R9 service session on Alpha only. Auto-return to R105 after one request.
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <algorithm>
#include <strings.h>
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "pico/unique_id.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/watchdog.h"
#include "tusb.h"
static char uid[17];
#include "cdc.hpp"
#include "mmb1.hpp"
static uint8_t drive;
static bool lost, aborting;
static unsigned arrived, started, configs;
#if defined(MODE_full) || defined(MODE_halo)
static unsigned hostStartUs;
#endif
static uint32_t cfgCRC;
static uint32_t ms() { return time_us_32() / 1000u; }
static unsigned oe(unsigned base) {
  unsigned v = 0;
  for (unsigned i = 0; i < 4; i++)
    if (io_bank0_hw->io[base + i].status & IO_BANK0_GPIO0_STATUS_OETOPAD_BITS)
      v |= 1u << i;
  return v;
}
template <class... Args> static void say(const char *fmt, Args... args) {
  static char text[320];
  snprintf(text, sizeof text, fmt, args...);
  uart_puts(uart0, text);
  uart_putc_raw(uart0, '\n');
}
static void pump() {
  watchdog_update();
  tuh_task_ext(0, false);
  tud_task_ext(0, false);
  if (uart_is_readable(uart0) && uart_getc(uart0) == '!')
    aborting = true;
  if (ms() - started > 90000 || oe(10) || oe(18))
    aborting = true;
}
extern "C" bool tuh_enum_descriptor_configuration_cb(uint8_t a, uint8_t,
                                                     const tusb_desc_configuration_t *cfg) {
  ++configs;
  unsigned n = cfg->wTotalLength;
  if (n < 9 || n > CFG_TUH_ENUMERATION_BUFSIZE)
    return false;
  auto p = (const uint8_t *)cfg;
  if (n == 32 && p[9] == 9 && p[10] == 4 && p[14] == 8 && p[15] == 6 && p[16] == 80) {
    tuh_bus_info_t path{};
    uint16_t vid, pid;
    if (!tuh_bus_info_get(a, &path) || path.rhport != 1 || path.hub_port != 1 || !path.hub_addr ||
        !tuh_vid_pid_get(path.hub_addr, &vid, &pid) || vid != 0x2109 || pid != 0x2822 ||
        !tuh_vid_pid_get(a, &vid, &pid) || vid != 0x8644 || pid != 0x800b || p[11] || p[13] != 2)
      return false;
    cfgCRC = mmb1::crc32(p, n);
  }
  return true;
}
extern "C" void tuh_msc_mount_cb(uint8_t a) {
  if (drive)
    lost = true;
  else {
    drive = a;
#if defined(MODE_full) || defined(MODE_halo)
    arrived = time_us_32() - hostStartUs;
#else
    // Preserve the measured scan and staging images' millisecond start.
    arrived = time_us_32() - started * 1000u;
#endif
  }
}
extern "C" void tuh_umount_cb(uint8_t a) {
  if (a == drive)
    lost = true;
}
static bool host() {
  if (dma_channel_is_claimed(7) || pio_sm_is_claimed(pio0, 0) || pio_sm_is_claimed(pio0, 1) ||
      pio_sm_is_claimed(pio0, 2))
    return false;
  pio_usb_configuration_t cfg = PIO_USB_DEFAULT_CONFIG;
  cfg.pin_dp = 16;
  cfg.tx_ch = 7;
  cfg.pio_tx_num = cfg.pio_rx_num = 0;
  tusb_rhport_init_t root{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
#if defined(MODE_full) || defined(MODE_halo)
  hostStartUs = time_us_32();
#endif
  started = ms();
  if (!tuh_configure(1, TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &cfg) || !tusb_init(1, &root))
    return false;
  while (!lost && !aborting && ms() - started < 5000) {
    pump();
    if (drive && tuh_mounted(drive) && configs >= 4 && ms() - started > 1950)
      break;
  }
  say("HOST configs=%u addr=%u arrive_us=%u cfg=%08x elapsed_ms=%u", configs, drive, arrived,
      cfgCRC, ms() - started);
  if (lost || aborting || !drive || !cfgCRC || !tuh_msc_mounted(drive))
    return false;
  tuh_bus_info_t p{};
  uint16_t v, d;
  if (!tuh_bus_info_get(drive, &p) || p.rhport != 1 || p.hub_port != 1 || !p.hub_addr ||
      !tuh_vid_pid_get(p.hub_addr, &v, &d) || v != 0x2109 || d != 0x2822 ||
      !tuh_vid_pid_get(drive, &v, &d) || v != 0x8644 || d != 0x800b)
    return false;
  say("DEVICE port=1 8644:800b luns=%u sectors=%lu size=%lu", tuh_msc_get_maxlun(drive),
      (unsigned long)tuh_msc_get_block_count(drive, 0),
      (unsigned long)tuh_msc_get_block_size(drive, 0));
  return tuh_msc_get_maxlun(drive) == 1 && tuh_msc_get_block_size(drive, 0) == 512 &&
         tuh_msc_get_block_count(drive, 0) > 0;
}
#if defined(MODE_scan) || defined(MODE_stage)
#include "inspect.hpp"
#else
#include "prove.hpp"
#endif
static void leave(bool rom = false) {
  uart_tx_wait_blocking(uart0);
  if (rom)
    reset_usb_boot(0, 0);
  watchdog_reboot(0, 0, 10);
  for (;;)
    tight_loop_contents();
}
int main() {
  static_assert(!PICO_RP2350A && PICO_NO_FLASH);
  for (unsigned p = 18; p <= 21; p++) {
    gpio_init(p);
    gpio_pull_down(p);
  }
  if (watchdog_enable_caused_reboot())
    reset_usb_boot(0, 0);
  watchdog_enable(2500, true);
  pico_get_unique_board_id_string(uid, sizeof uid);
  if (strcmp(uid, "A1257247063E2178") || oe(18) || oe(10))
    reset_usb_boot(0, 0);
  set_sys_clock_khz(120000, true);
  uart_init(uart0, 115200);
  gpio_pull_up(33);
  gpio_set_function(32, GPIO_FUNC_UART);
  gpio_set_function(33, GPIO_FUNC_UART);
  tusb_rhport_init_t dev{TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
  if (!tusb_init(0, &dev))
    reset_usb_boot(0, 0);
  static char cmd[2][48]{};
  unsigned len[2]{};
  auto limit = make_timeout_time_ms(60000);
  while (!time_reached(limit)) {
    watchdog_update();
    tud_task_ext(0, false);
    for (unsigned j = 0; j < 2; j++) {
      if (!j ? !uart_is_readable(uart0) : !tud_cdc_available())
        continue;
      int c = j ? tud_cdc_read_char() : uart_getc(uart0);
      char *line = cmd[j];
      auto &i = len[j];
      if (c != '\n') {
        if (c > 31 && i < 47)
          line[i++] = char(c);
        continue;
      }
      line[i] = 0;
      i = 0;
      if (!strcmp(line, "id"))
        say("LINK 1.0 uid=%s via=uart build=USB103 audio_oe=%u sd_oe=%u", uid, oe(18), oe(10));
      if (!strcmp(line, "bootsel") || !strcmp(line, "BOOTSEL"))
        leave(true);
      if (!strcmp(line, "reboot"))
        leave();
      if (j || !line[0] || strcmp(line, action))
        continue;
      const bool ok = !oe(10) && !oe(18) && host() && run();
      say("END pass=%u lost=%u abort=%u audio_oe=%u sd_oe=%u elapsed_ms=%u", ok, lost, aborting,
          oe(18), oe(10), ms() - started);
      leave();
    }
  }
  leave();
}
