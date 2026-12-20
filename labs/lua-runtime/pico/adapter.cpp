// Processor 0 owns all Lua states. Processor 1 consumes complete tone copies
// and MIDI events. No VM, file access or borrowed Lua memory on that core.
#include "adapter.hpp"
#include "audio.hpp"
#include "engine.hpp"
#include "hardware/clocks.h"
#include "hardware/uart.h"
#if MM_R69
#include "record.hpp"
#endif
#include "pico/stdlib.h"
#include "station.hpp"
#include "streams.hpp"
#include "tusb.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {
static_assert(std::is_trivially_copyable_v<mm::Tone>);
mm::Library sources(8192);
mm::Station station(sources);
lab::Streams streams{station};
unsigned drops = 0;
#if !MM_CDC_ONLY
mm::Ring<mm::Tone, 1> settings;
mm::Ring<engine::Midi, 64> messages;
mm::Instrument player;
bool changed = true;
void notify(int p, int status, int key, int value) {
  engine::Midi e{uint8_t(p), uint8_t(status >> 4), uint8_t(status), uint8_t(key), uint8_t(value)};
  if (!messages.push(&e, 1)) ++drops;
}
#endif
} // namespace
#if !MM_CDC_ONLY
namespace engine {
bool init() {
  return true;
}
void reset() {
  player.panic();
  messages.discard();
}
bool process(Input in, Output out, Events midi) {
  settings.pop(static_cast<mm::Tone *>(&player.live), 1);
  auto event = [](Midi e) {
    if (!e.port && e.status == 144)
      player.note(e.data1, e.data2);
    else if (!e.port && e.status == 176)
      player.panic();
    else
      player.midi(e.port, e.status, e.data1, e.data2);
  };
  Midi e;
  for (unsigned i = 0; i < 16 && messages.pop(&e, 1); ++i)
    event(e);
  for (auto u : midi)
    event(u);
  float audio[frames];
  player.render(audio);
  for (int i = 0; i < frames; i++) {
    out[i] = in[i];
    out[i].sample[0] = out[i].sample[1] = int16_t(audio[i] * 32767);
  }
  return !player.faults;
}
} // namespace engine
#endif
namespace lab {
namespace {
uint32_t gap, prior, turn, commandUs;
uint32_t rx[2], rxErrors[2], matches[2], sent[2];
bool looping = false;
uint64_t injectAt;
constexpr const char *questions[] = {"eval print(17+1)\n", "eval print(21+2)\n"};
constexpr const char *answers[] = {"18\n", "23\n"};
unsigned offsets[2];
void measureInput(int p, char b) {
  auto begin = time_us_32();
  streams.receive(p, b);
  if (b == '\r' || b == '\n' || b == 3) {
    commandUs = std::max(commandUs, time_us_32() - begin);
#if !MM_CDC_ONLY
    changed = true;
#endif
  }
}
void uartTick(unsigned i, bool inject) {
  auto u = uart_get_instance(i);
  const auto p = uartPort(i);
  for (int j = 0; j < 20 && uart_is_readable(u); j++) {
    ++rx[i];
    auto dr = uart_get_hw(u)->dr;
    constexpr auto corrupt = UART_UARTDR_FE_BITS | UART_UARTDR_PE_BITS | UART_UARTDR_BE_BITS;
    if (dr & (corrupt | UART_UARTDR_OE_BITS)) ++rxErrors[i];
    if (!(dr & corrupt)) measureInput(p, char(dr & UART_UARTDR_DATA_BITS));
  }
#if MM_WIRED_UART
  streams.drain(p, 16, [u](const char *data, size_t limit) {
    size_t n = 0;
    while (n < limit && uart_is_writable(u))
      uart_putc_raw(u, data[n++]);
    return n;
  });
#else
  auto &port = station.ports[p];
  // In loopback RX only sees stimulus. Never feed an interpreter's answer
  // back to its own prompt.
  if (inject && offsets[i] == 0) offsets[i] = 1;
  for (int j = 0; j < 12 && offsets[i] && uart_is_writable(u); ++j) {
    uart_putc_raw(u, questions[i][offsets[i]++ - 1]);
    if (!questions[i][offsets[i] - 1]) {
      offsets[i] = 0;
      sent[i]++;
    }
  }
  if (!port.output.empty()) {
    if (port.output == answers[i]) matches[i]++;
    port.output.clear();
  }
#endif
}
} // namespace
void init() {
  station.synth.memory.capacity = 104 * 1024;
#if !MM_CDC_ONLY
  station.synth.notify = notify;
#endif
  station.limits.slice = 128;
  for (unsigned i = 0; i < MM_UART_COUNT; ++i) {
    auto u = uart_get_instance(i);
#if MM_WIRED_UART
#if PICO_RP2350
    static_assert(!PICO_RP2350A, "GP32 and GP40 require RP2350B");
    unsigned tx = i ? 40 : 32;
#else
    unsigned tx = i ? 20 : 0;
#endif
    // Route idle-high RX before enabling the receiver. The bridge starts high-Z.
    gpio_pull_up(tx + 1);
    gpio_set_function(tx + 1, GPIO_FUNC_UART);
#endif
    uart_init(u, 115200);
#if MM_WIRED_UART
    gpio_set_function(tx, GPIO_FUNC_UART);
#else
    hw_set_bits(&uart_get_hw(u)->cr, UART_UARTCR_LBE_BITS);
#endif
  }
  station.boot(0);
  station.take(0);
}
bool lineStart() {
  return station.ports[0].input.empty() && station.ports[0].upload.empty();
}
void input(char c) {
  measureInput(0, c);
}
void disconnect() {
  streams.reset(0);
}
bool special(const char *s) {
  auto &usb = station.ports[0];
  if (!std::strcmp(s, "probe")) {
    char data[320];
    auto &m = station.synth.memory;
    size_t unused = 0;
#if MM_LEASE_STACK
    while (unused < m.stack && station.workspace[unused] == 0xa5)
      ++unused;
#endif
    snprintf(data, sizeof data,
             "lua=%u peak=%u gap_us=%u turn_us=%u command_us=%u rx=%u,%u sent=%u,%u match=%u,%u drops=%u "
             "errors=%u clock=%u uarts=%u stack_used=%u rx_errors=%u,%u\n",
             unsigned(m.lua), unsigned(m.peak), unsigned(gap), unsigned(turn), unsigned(commandUs),
             unsigned(rx[0]), unsigned(rx[1]), unsigned(sent[0]), unsigned(sent[1]), unsigned(matches[0]),
             unsigned(matches[1]), drops, station.errors, clock_get_hz(clk_sys), unsigned(MM_UART_COUNT),
             unsigned(m.stack - unused), unsigned(rxErrors[0]), unsigned(rxErrors[1]));
    usb.write(data);
  } else if (!std::strcmp(s, "zero")) {
    gap = turn = commandUs = drops = 0;
    station.errors = 0;
    for (int i = 0; i < 2; i++)
      rx[i] = rxErrors[i] = sent[i] = matches[i] = 0;
    station.synth.memory.peak = station.synth.memory.lua;
    usb.write("OK\n");
  } else if (!MM_WIRED_UART && (!std::strcmp(s, "ports 1") || !std::strcmp(s, "ports 0"))) {
    looping = s[6] == '1';
    usb.write("OK\n");
  } else
    return false;
  return true;
}
void poll(bool mounted) {
  auto start = time_us_32();
  if (prior) gap = std::max(gap, start - prior);
  prior = start;
  auto t = time_us_64();
  bool inject = looping && t >= injectAt;
  if (inject) injectAt = t + 50000;
  for (unsigned i = 0; i < MM_UART_COUNT; ++i)
    uartTick(i, inject);
#if MM_R69
  // Core 0 owns both the settings and the silent transport. No Lua timer job.
  static uint64_t lastMs;
  auto ms = t / 1000;
  if (ms != lastMs) {
    if (recording::song.transport().playing) recording::song.advance((ms - lastMs) * 48);
    lastMs = ms;
  }
#endif
  if (station.openMask) {
    auto before = time_us_32();
    if (station.step(t / 1000)) {
      turn = std::max(turn, time_us_32() - before);
#if !MM_CDC_ONLY
      if (!station.busy()) changed = true;
      for (auto &j : station.jobs)
        if (j && j->co && j->wake > t / 1000) changed = true;
#endif
    }
  } else
    station.now = t / 1000;
#if !MM_CDC_ONLY
  if (changed && settings.push(&station.synth.live, 1)) changed = false;
#endif
  if (mounted && streams.drain(0, std::min<unsigned>(128, tud_cdc_write_available()),
                               [](const char *data, size_t n) { return tud_cdc_write(data, n); }))
    tud_cdc_write_flush();
}
} // namespace lab
