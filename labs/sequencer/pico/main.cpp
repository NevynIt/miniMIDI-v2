#include "grooves.hpp"
#include "mini/sequencer.hpp"
#include "pico/stdlib.h"
#include "tusb.h"
#include <cstdio>
#include <cstring>
namespace {
using namespace mini;
unsigned usbDrops, peakUs, overruns;
int selected = 5;
bool arpMode = false;
uint8_t last = 0;
void output(void *, const Output &o) {
  if (o.port == Port::Cue || !tud_midi_mounted()) return;
  auto m = o.midi;
  uint8_t code = m.status >> 4;
  if (code == 15) code = m.status == 242 ? 3 : (m.status < 248 ? 2 : 15);
  uint8_t packet[] = {code, m.status, m.a, m.b};
  if (!tud_midi_packet_write(packet)) ++usbDrops;
}
Sequencer seq({nullptr, output});
void say(const char *line) {
  if (tud_cdc_connected() && tud_cdc_write_available() >= strlen(line)) tud_cdc_write_str(line);
}
void show() {
  auto t = seq.transport();
  char buffer[246];
  snprintf(buffer, sizeof buffer,
           "\r\n%s  %d BPM  track %d/%c  beat %lu  %s%s\r\n%u rows, %u active, peak %u us/tick, late "
           "%u, full %u, USB drops %u\r\n",
           t.playing ? "PLAY" : "STOP", t.milliBpm / 1000, selected + 1,
           char('A' + seq.head(selected).slot), (unsigned long)(t.position / beat + 1),
           t.recorder >= 0 ? "REC " : "", arpMode ? "ARP" : "keys", seq.rows(), seq.voices(), peakUs,
           overruns, seq.stats().overflow, usbDrops);
  say(buffer);
}
void key(Midi m) {
  if (arpMode)
    seq.input(Input::Arp, m, selected);
  else
    seq.input(Input::Monitor, m, selected);
  seq.input(Input::Record, m, selected);
}
void cmd(char c) {
  auto t = seq.transport();
  Target target{selected, seq.head(selected).slot};
  auto when = t.playing ? When::NextBar : When::Now;
  Result r;
  if (c >= '1' && c <= '8') {
    if (last) key(Midi::note(last, 0, selected));
    last = 0;
    selected = c - '1';
  } else if (c == ' ') {
    if (last) key(Midi::note(last, 0, selected));
    last = 0;
    if (t.playing)
      seq.stop();
    else
      seq.play();
  } else if (c == '+' || c == '-')
    r = seq.tempo(t.milliBpm + (c == '+' ? 2000 : -2000));
  else if (c == 'm') {
    auto m = seq.mix(selected);
    m.mute = !m.mute;
    seq.mix(selected, m);
  } else if (c == 'a' || c == 'b' || c == 'f')
    r = seq.request({Op::Scene, {0, c == 'a' ? 0 : c == 'b' ? 1 : 2}, when});
  else if (c == 'r') {
    if (t.recorder >= 0)
      seq.endTake();
    else
      r = seq.overdub(selected);
  } else if (c == 'u')
    r = seq.undo(target);
  else if (c == 'c')
    r = seq.capture(target);
  else if (c == 'o')
    seq.markOne();
  else if (c == '!') {
    seq.panic();
    last = 0;
  } else if (c == 'p') {
    if (last) {
      key(Midi::note(last, 0, selected));
      last = 0;
    }
    arpMode = !arpMode;
  } else if (c == '?')
    say("\r\nminiMIDI  /  SPACE run-stop   +/- tempo   1..8 track   m mute\r\na b f scenes   o mark "
        "one   r overdub   u undo   c capture\r\np arp   z x v n keys (repeat key to lift)   ! panic   "
        ". stats\r\n");
  else if (c == 'z' || c == 'x' || c == 'v' || c == 'n') {
    int k = c == 'z' ? 60 : c == 'x' ? 63 : c == 'v' ? 67 : 70;
    if (last) key(Midi::note(last, 0, selected));
    last = last == k ? 0 : k;
    if (last) key(Midi::note(k, 96, selected));
  } else if (c != '.')
    return;
  if (!r) say("Unavailable here. For Capture, play two complete bars first.\r\n");
  show();
}
} // namespace
int main() {
  gpio_init(PICO_DEFAULT_LED_PIN);
  gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
  tusb_init();
  demo::load(seq);
  seq.play();
  uint64_t next = time_us_64();
  bool connected = false;
  while (true) {
    tud_task();
    if (!connected && tud_cdc_connected()) cmd('?');
    connected = tud_cdc_connected();
    for (unsigned i = 0; i < 8 && tud_cdc_available(); ++i)
      cmd(char(tud_cdc_read_char()));
    tud_cdc_write_flush();
    uint8_t pkt[4];
    for (unsigned i = 0; i < 16 && tud_midi_packet_read(pkt); ++i) {
      Midi m{pkt[1], pkt[2], pkt[3], uint8_t(pkt[0] >> 4)};
      if (m.status >= 248 || m.status == 242)
        seq.input(Input::Clock, m);
      else if (m.status < 240)
        key(m);
    }
    auto now = time_us_64();
    if (now >= next) {
      if (now - next >= 1000) overruns++;
      // Each service window is 48 reference frames. No time spent waiting for a USB host.
      next += 1000;
      auto start = time_us_32();
      seq.advance(48);
      auto elapsed = time_us_32() - start;
      if (elapsed > peakUs) peakUs = elapsed;
      auto t = seq.transport();
      gpio_put(PICO_DEFAULT_LED_PIN, t.playing && t.position % beat < beat / 7);
    }
  }
}
