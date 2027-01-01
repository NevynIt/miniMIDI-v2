#pragma once
#include "reader.h"

// The USB owner runs this only on explicit request, outside the MIDI callbacks.
// No filesystem mount and no sector contents on the wire.
namespace check {
using ports::Byte;
inline Byte sd;
inline void scan() {
  char status[96];
  Byte block[512];
  bool open = sd_ready();
  if (!open)
    mount_sd(status, sizeof status);
  sd = !sd_ready() ? 0 : read_sd(0, block) ? 2 : 1;
  if (!open)
    close_sd();
}

// TinyUSB owns the buffer until its asynchronous control transfer completes.
// An unplug or a reused interface must not inherit another keyboard's name.
alignas(4) inline uint16_t product[64];
inline bool busy;
inline void named(tuh_xfer_t *x) {
  busy = false;
  auto &p = ports::list[x->user_data >> 8];
  if (p.version != (x->user_data & 255) || p.address != x->daddr ||
      x->result != XFER_RESULT_SUCCESS || x->actual_len < 2 ||
      (product[0] >> 8) != TUSB_DESC_STRING)
    return;
  unsigned n = 0;
  for (unsigned j = 1; j * 2 + 1 < x->actual_len &&
                       j * 2 + 1 < (product[0] & 255) && n + 1 < sizeof p.name;
       ++j) {
    auto c = product[j];
    p.name[n++] = c >= 32 && c <= 126 && c != '|' ? char(c) : '?';
  }
  p.name[n] = 0;
}
inline void names() {
  if (busy)
    return;
  for (unsigned i = 0; i < ports::count; ++i) {
    auto &p = ports::list[i];
    if (!p.rx || p.attempted || !tuh_mounted(p.address))
      continue;
    busy = true;
    if (tuh_descriptor_get_product_string(p.address, 0x409, product,
                                          sizeof product, named,
                                          (i << 8) | p.version)) {
      p.attempted = true;
      return;
    }
    busy = false;
  }
}

inline void report() {
  constexpr Byte hub = CFG_TUH_DEVICE_MAX + 1;
  uint16_t vid = 0, pid = 0;
  bool online = tuh_mounted(hub) && tuh_vid_pid_get(hub, &vid, &pid);
  // One bounded response fits the CDC TX FIFO even with seven named inputs.
  char line[1024];
  unsigned n = 0;
  auto put = [&](const char *s) {
    while (*s)
      line[n++] = *s++;
  };
  auto hex = [&](unsigned value, int digits) {
    while (digits--)
      line[n++] = "0123456789abcdef"[(value >> (digits * 4)) & 15];
  };
  put("CHECK1 ");
  hex(sd, 1);
  hex(online, 1);
  hex(vid, 4);
  hex(pid, 4);
  for (unsigned i = 0; i < ports::count; ++i) {
    auto &p = ports::list[i];
    if (!p.rx && !p.tx)
      continue;
    put("|MIDI ");
    hex(i, 1);
    hex(p.version, 2);
    hex(p.socket, 2);
    hex(p.vendor, 4);
    hex(p.product, 4);
    hex(p.rx, 2);
    hex(p.tx, 2);
    hex(p.notes, 8);
    hex(p.note, 2);
    hex(p.channel, 2);
    put(" ");
    put(p.name);
  }
  put("|END\n");
  if (tud_cdc_write_available() >= n) {
    tud_cdc_write(line, n);
    tud_cdc_write_flush();
  }
}
inline void input(int v) {
  static char cmd[8];
  static unsigned pos;
  if (v == '\n') {
    cmd[pos] = 0;
    pos = 0;
    if (!strcmp(cmd, "id")) {
      tud_cdc_write_str(PICO_NO_FLASH ? "MMHW1 rp2040-pizero ram\n"
                                      : "MMHW1 rp2040-pizero rack\n");
      tud_cdc_write_flush();
    } else if (!strcmp(cmd, "scan") || !strcmp(cmd, "check")) {
      if (cmd[0] == 's') {
        scan();
        for (auto &p : ports::list)
          if (!p.name[0])
            p.attempted = false;
      }
      names();
      report();
    }
  } else if (v != '\r' && pos < sizeof cmd - 1)
    cmd[pos++] = v;
}
} // namespace check
