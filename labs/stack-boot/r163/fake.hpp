// Provided only to the native replay. No SDK, system USB, file or audio access.
#pragma once
#include "tusb_config.h"
#include <array>
#include <cassert>
#include <deque>
#include <vector>
namespace fake {
using Packet = std::array<uint8_t, 4>;
std::deque<Packet> rx[5];
std::vector<Packet> tx[5];
std::deque<uint8_t> din;
unsigned hubPort[5], vid[5], pid[5], alt, dp, dma, pcBytes, packets;
int16_t last[96];
bool sd = true, valid = true, free = true, select = true;
uint32_t token;
bool pop(int i, uint8_t *p) {
  if (rx[i].empty())
    return false;
  memcpy(p, rx[i].front().data(), 4);
  rx[i].pop_front();
  return true;
}
bool write(int i, const uint8_t *p) {
  tx[i].push_back({p[0], p[1], p[2], p[3]});
  return true;
}
} // namespace fake
volatile Iso iso;
void init_packets() {}
void publish(unsigned k, const int16_t *s) {
  memcpy(fake::last, s, 192);
  iso.produced = k + 1;
  fake::packets++;
}
struct tusb_desc_configuration_t {
  uint8_t size, type;
  uint16_t wTotalLength;
};
struct tuh_bus_info_t {
  unsigned hub_addr = 5, hub_port;
};
bool tuh_bus_info_get(int a, tuh_bus_info_t *b) {
  b->hub_port = fake::hubPort[a];
  b->hub_addr = b->hub_port ? 5 : 0;
  return true;
}
bool tuh_vid_pid_get(int a, uint16_t *v, uint16_t *p) {
  *v = fake::vid[a];
  *p = fake::pid[a];
  return true;
}
bool tud_audio_mounted() { return true; }
bool tud_mounted() { return true; }
bool tuh_mounted(int) { return true; }
void tud_audio_clear_ep_out_ff() {}
void tud_audio_clear_ep_in_ff() {}
unsigned tud_audio_available() { return 192; }
unsigned tud_audio_read(void *d, unsigned n) {
  memset(d, 1, n);
  return n;
}
unsigned tud_audio_write(const void *, unsigned n) {
  fake::pcBytes += n;
  return n;
}
bool tud_midi_packet_read(uint8_t *p) { return fake::pop(4, p); }
bool tud_midi_packet_write(const uint8_t *p) { return fake::write(4, p); }
bool tuh_midi_packet_read(int i, uint8_t *p) { return fake::pop(i, p); }
bool tuh_midi_packet_write(int i, const uint8_t *p) {
  return fake::write(i, p);
}
unsigned tuh_midi_itf_get_index(unsigned a, int) { return a - 1; }
bool tuh_midi_mounted(int) { return true; }
void tuh_midi_write_flush(int) {}
bool tuh_msc_mounted(int) { return true; }
int tuh_msc_get_block_size(int, int) { return 512; }
unsigned tuh_msc_get_block_count(int, int) { return 2048; }
struct Status {
  unsigned status{}, data_residue{};
};
struct tuh_msc_complete_data_t {
  Status *csw;
  unsigned user_arg;
};
bool tuh_msc_read10(int, int, uint8_t *b, unsigned lba, int,
                    bool (*)(uint8_t, const tuh_msc_complete_data_t *),
                    unsigned token) {
  fake::token = token;
  memset(b, lba, 512);
  return true;
}
enum xfer_result_t { XFER_RESULT_FAILED, XFER_RESULT_SUCCESS };
constexpr unsigned TUSB_REQ_GET_INTERFACE = 10;
struct tusb_control_request_t {
  unsigned bmRequestType, bRequest, wIndex, wLength, wValue;
};
struct tuh_xfer_t {
  unsigned daddr;
  tusb_control_request_t *setup;
  uint8_t *buffer;
  xfer_result_t result;
};
bool tuh_interface_set(int, int, unsigned alt, void *, uintptr_t addr) {
  *reinterpret_cast<xfer_result_t *>(addr) = XFER_RESULT_SUCCESS;
  fake::alt = alt;
  return true;
}
bool tuh_control_xfer(tuh_xfer_t *x) {
  x->result = XFER_RESULT_SUCCESS;
  *x->buffer = fake::alt;
  return fake::select;
}
struct uart_inst_t {
  unsigned dr;
};
uart_inst_t channel, *uart0 = &channel;
uart_inst_t *uart_get_hw(uart_inst_t *u) { return u; }
bool uart_is_readable(uart_inst_t *) { return !fake::din.empty(); }
bool uart_is_writable(uart_inst_t *) { return true; }
uint8_t uart_getc(uart_inst_t *) {
  auto b = fake::din.front();
  fake::din.pop_front();
  return b;
}
void uart_init(uart_inst_t *, int baud) { assert(baud == 31250); }
void uart_deinit(uart_inst_t *) {}
struct i2c_inst_t {
} * i2c0, *i2c1;
void i2c_init(i2c_inst_t *, int) {}
void i2c_deinit(i2c_inst_t *) {}
int i2c_write_timeout_us(i2c_inst_t *, int, const uint8_t *, unsigned n, bool,
                         int) {
  return n;
}
int i2c_read_timeout_us(i2c_inst_t *, int, uint8_t *b, unsigned n, bool, int) {
  memset(b, 42, n);
  return n;
}
constexpr unsigned clk_sys = 0, GPIO_FUNC_I2C = 1, GPIO_FUNC_UART = 2,
                   NUM_BANK0_GPIOS = 48, pio0 = 0;
void gpio_set_function(unsigned, int) {}
void gpio_pull_up(unsigned) {}
void gpio_init(unsigned) {}
void gpio_disable_pulls(unsigned) {}
unsigned clock_get_hz(int) { return r163::board[R163_BOARD].mhz * 1000000; }
struct pio_program_t {
  int length, origin;
};
bool pio_can_add_program_at_offset(int, pio_program_t *, int) {
  return fake::free;
}
bool pio_sm_is_claimed(int, unsigned) { return false; }
bool dma_channel_is_claimed(int) { return false; }
struct pio_usb_configuration_t {
  unsigned pin_dp, tx_ch;
  void *alarm_pool;
};
#define PIO_USB_DEFAULT_CONFIG                                                 \
  {}
void *alarm_pool_get_default() { return &channel; }
constexpr int TUSB_ROLE_DEVICE = 1, TUSB_ROLE_HOST = 2, TUSB_SPEED_FULL = 3,
              TUH_CFGID_RPI_PIO_USB_CONFIGURATION = 4;
struct tusb_rhport_init_t {
  int role, speed;
};
bool tuh_configure(int, int, pio_usb_configuration_t *c) {
  fake::dp = c->pin_dp;
  fake::dma = c->tx_ch;
  return true;
}
bool tusb_init(int port, tusb_rhport_init_t *cfg) {
  return port + 1 == cfg->role;
}
void tud_task_ext(int, bool) {}
void tuh_task_ext(int, bool) {}
unsigned time_us_32() { return 10000; }
void mount_sd(char *, unsigned) {}
bool sd_ready() { return fake::sd; }
void close_sd() {}
bool read_sd(unsigned lba, uint8_t *b) {
  memset(b, lba, 512);
  return fake::valid;
}
void reset_usb_boot(int, int) { throw 1; }
void watchdog_reboot(int, int, int) { throw 2; }
void tight_loop_contents() { assert(false); }
