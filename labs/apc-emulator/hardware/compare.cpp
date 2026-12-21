// R20, volatile program for the assigned C only. No flash, SD, audio or shared bus.
#ifdef APC_R85
#include "../r85/protocol.hpp"
#endif
#include "pico/stdlib.h"
#include "hardware/watchdog.h"
#include "hardware/structs/timer.h"
#include "yd_bench.hpp"
#include <cstdio>
#include <cstring>
#include "apc.hpp" // Probe Hub mk2 descriptor gate, hub discovery and bulk OUT EP 01

// The runner reads the flash ID with the registered probe before RAM loading.
// Place its result outside the CRT's cleared .bss. Check the straps separately.
extern "C" {
char __uninitialized_ram(r20_uid)[17];
}
namespace {
uint32_t rxerr, overflow, sent, failed;
uint8_t rx[32];
bool receiving, listening;
struct Event {
  uint32_t us;
  uint8_t cable, status, a, b;
};
Event events[256];
unsigned put, get;

void receive_done(tuh_xfer_t *x) {
  receiving = false;
  if (x->result != XFER_RESULT_SUCCESS || x->actual_len > sizeof(rx) || x->actual_len % 4) {
    ++rxerr;
    listening = false;
    return;
  }
  for (unsigned i = 0; i < x->actual_len; i += 4) {
    auto m = rx + i;
    unsigned cin = m[0] & 15;
    if ((m[0] >> 4) > 1 || (cin != 8 && cin != 9 && cin != 11) || cin != (m[1] >> 4))
      continue;
    if (put - get == 256) {
      ++overflow;
      continue;
    }
    events[put++ & 255] = {time_us_32(), uint8_t(m[0] >> 4), m[1], m[2], m[3]};
  }
}

bool online() {
  uint16_t vid, pid;
  return usb::address && tuh_mounted(usb::address) && tuh_vid_pid_get(usb::address, &vid, &pid) &&
         vid == 0x09e8 && pid == 0x004e;
}

bool listen() {
  if (!online() || listening)
    return false;
  const auto &node = usb::tree[usb::address];
  // Match the sole mk2 MIDI IN endpoint and its two embedded MIDI jacks.
  constexpr uint8_t tail[] = {9, 5, 0x81, 2, 32, 0, 0, 0, 0, 8, 0x25, 1, 2, 0x21, 0x23, 0, 0};
  if (node.len != 145 || memcmp(node.desc + node.len - sizeof(tail), tail, sizeof(tail)))
    return false;
  tusb_desc_endpoint_t ep{};
  ep.bLength = 7;
  ep.bDescriptorType = 5;
  ep.bEndpointAddress = 0x81;
  ep.bmAttributes.xfer = TUSB_XFER_BULK;
  ep.wMaxPacketSize = 32;
  return listening = tuh_edpt_open(usb::address, &ep);
}

void pump() {
  tuh_task_ext(0, false);
  if (!usb::address)
    busy_wait_us_32(24); // Pace pre-mount polling on warm starts.
  if (!listening || receiving || !online())
    return;
  tuh_xfer_t x{};
  x.daddr = usb::address;
  x.ep_addr = 0x81;
  x.buflen = sizeof(rx);
  x.buffer = rx;
  x.complete_cb = receive_done;
  receiving = tuh_edpt_xfer(&x);
  if (!receiving) {
    listening = false;
    ++rxerr;
  }
}

uint8_t out[32];
bool busy, success;
void complete(tuh_xfer_t *x) {
  success = x->result == XFER_RESULT_SUCCESS && x->actual_len == x->user_data;
  busy = false;
}
bool write_usb(unsigned length) {
  if (!online() || busy || !length || length > sizeof(out))
    return false;
  tuh_xfer_t x{};
  x.daddr = usb::address;
  x.ep_addr = 1;
  x.buflen = x.user_data = length;
  x.buffer = out;
  x.complete_cb = complete;
  success = false;
  busy = tuh_edpt_xfer(&x);
  uint64_t deadline = time_us_64() + 150000;
  while (busy && time_us_64() < deadline)
    pump();
  if (success)
    sent += length / 4;
  else
    ++failed;
  return success;
}

bool lamp(uint8_t n) {
  return n < 40 || (n >= 64 && n < 72) || (n >= 82 && n <= 86) || n == 91 || n == 93;
}
void clear() {
  unsigned used = 0;
  for (unsigned n = 0; n < 94; ++n)
    if (lamp(n)) {
      out[used++] = 0x19;
      out[used++] = n < 40 ? 0x96 : 0x90;
      out[used++] = n;
      out[used++] = 0;
      if (used == sizeof(out) || n == 93) {
        if (!write_usb(used))
          break;
        used = 0;
      }
    }
}

int nibble(char c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  return -1;
}
// No general USB or arbitrary SysEx passthrough. Only panel lights and the
// documented 1-range RGB command. One transaction at a time, cable 1.
bool lights(const char *line) {
  if (busy)
    return false;
  unsigned count = strlen(line);
  if (!count || count > 48 || (count % 2))
    return false;
  uint8_t msg[24];
  for (unsigned j = 0; j < count; j += 2) {
    int a = nibble(line[j]), b = nibble(line[j + 1]);
    if (a < 0 || b < 0)
      return false;
    msg[j / 2] = a * 16 + b;
  }
  if (msg[0] == 0xf0) {
    constexpr uint8_t header[] = {0xf0, 0x47, 0x7f, 0x4e, 0x24, 0, 8};
    if (count != 32 || memcmp(header, msg, 7) || msg[15] != 0xf7 || msg[7] > msg[8] || msg[8] >= 40)
      return false;
    for (int i = 9; i < 15; i += 2)
      if (msg[i] > 1 || msg[i + 1] > 127)
        return false;
    for (int i = 0; i < 5; i++) {
      out[i * 4] = 0x14;
      memcpy(out + 4 * i + 1, msg + 3 * i, 3);
    }
    out[20] = 0x15;
    out[21] = 0xf7;
    out[22] = out[23] = 0;
    return write_usb(24);
  }
  if (count % 6)
    return false;
  for (unsigned k = 0; k < count / 6; ++k) {
    auto m = msg + 3 * k;
    if (!(m[0] == 0x80 || (m[0] == 0x86 && m[1] < 40) ||
          (m[0] >= 0x90 && m[0] <= (m[1] < 40 ? 0x9f : 0x90))) ||
        !lamp(m[1]) || m[2] > 127)
      return false;
    out[4 * k] = 0x10 | (m[0] >> 4);
    memcpy(out + 4 * k + 1, m, 3);
  }
  return write_usb(count / 6 * 4);
}

void reply(const char *s) {
  uart_puts(uart0, s);
  uart_putc_raw(uart0, '\n');
}
#ifdef APC_R85
#include "../r85/bridge.inc"
#endif
void command(const char *line) {
#ifdef APC_R85
  if (line[0] == 'M' || line[0] == 'R' || line[0] == 'T')
    return replay(line);
  if (!strcmp(line,"build"))
    return reply("R85 C " "5044187858B16B0C");
#endif
  char text[120];
  if (!strcmp(line, "who")) {
    snprintf(text, sizeof text, "R20 C %s %s tx=%lu fail=%lu rx=%u over=%lu err=%lu in=%d", r20_uid,
             online() ? "09e8:004e" : "absent", sent, failed, put, overflow, rxerr, listening);
    reply(text);
  } else if (!strcmp(line, "listen"))
    reply(listen() ? "OK" : "ERR IN");
  else if (!strcmp(line, "return")) {
    reply("BYE");
    uart_tx_wait_blocking(uart0);
    watchdog_reboot(0, 0, 20);
    while (true)
      tight_loop_contents();
  } else if (!strcmp(line, "read")) {
    if (put == get)
      return reply("-");
    auto e = events[get++ & 255];
    snprintf(text, sizeof text, "%lu %u %02x%02x%02x", e.us, e.cable, e.status, e.a, e.b);
    reply(text);
  } else if (!strcmp(line, "off")) {
    unsigned was = sent;
    clear();
    reply(sent == was + 55 ? "OK" : "ERR off");
  } else if (line[0] == 'L' && lights(line + 1)) {
    snprintf(text, sizeof text, "OK %s", line + 1);
    reply(text); // echo the bytes only after a full successful transfer
  } else
    reply("ERR");
}
} // namespace

int main() {
  timer_hw->dbgpause = 0; // Core 1 remains halted under SWD. Keep timer running.
  gpio_pull_up(yd::uart_rx);
  for (unsigned pin = yd::id0; pin <= yd::id1; ++pin) {
    gpio_init(pin);
    gpio_pull_up(pin);
  }
  busy_wait_us_32(500);
  auto first = gpio_get_all();
  busy_wait_us_32(500);
  if (yd::identify(first, gpio_get_all()) != 1 || memcmp(r20_uid, "5044187858B16B0C", 17)) {
    watchdog_reboot(0, 0, 20);
    while (true)
      tight_loop_contents();
  }
  uart_init(uart0, 115200);
  gpio_pull_up(yd::uart_rx);
  gpio_set_function(yd::uart_tx, GPIO_FUNC_UART);
  gpio_set_function(yd::uart_rx, GPIO_FUNC_UART);
  watchdog_enable(6000, false);
  tusb_rhport_init_t host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
  busy_wait_ms(100);
  usb::running = tusb_init(0, &host);
  uint64_t expiry = time_us_64() + 15000000;
  char line[52];
  unsigned used = 0;
  while (time_us_64() < expiry) {
    watchdog_update();
    pump();
    if (!uart_is_readable(uart0))
      continue;
    char c = uart_getc(uart0);
    if (c == '\n') {
      if (used < sizeof(line)) {
        line[used] = 0;
        command(line);
        expiry = time_us_64() + 15000000;
      }
      used = 0;
    } else if (used < sizeof(line))
      line[used++] = c;
  }
  clear();
  watchdog_reboot(0, 0, 20);
  while (true)
    tight_loop_contents();
}
