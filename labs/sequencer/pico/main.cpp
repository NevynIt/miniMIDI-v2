#include "engine.hpp"
#include "mini/sequencer.hpp"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "tusb.h"
#include "usb.hpp"
#include <cstdio>
#include <cstring>
namespace {
using namespace mini;
unsigned usbDrops, peakUs, overruns;
int selected = 5;
uint32_t audioPeak;
uint8_t last = 0;
void output(void *, const Output &o) {
  if (o.port == Port::Cue || !tud_midi_mounted()) return;
  auto m = o.midi;
  uint8_t code = m.status >> 4;
  if (code == 15) code = m.status == 242 ? 3 : (m.status < 248 ? 2 : 15);
  uint8_t packet[] = {code, m.status, m.a, m.b};
  if (!tud_midi_packet_write(packet)) ++usbDrops;
}
train::Engine engine({nullptr, output});
auto &music = engine.music;
auto &seq = music.seq;

void render() {
  while (true) {
    if (!engine.ready()) {
      __wfe();
      continue;
    }
    const auto start = time_us_32();
    train::Stereo block[64];
    engine.render(block);
    // Filling the ring with no host is harmless. The first poll discards stale audio.
    train::capture.push(block, 64);
    const auto elapsed = time_us_32() - start;
    using Cursor = train::Engine::Events;
    if (elapsed > Cursor::read(audioPeak)) Cursor::publish(audioPeak, elapsed);
  }
}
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
           t.recorder >= 0 ? "REC " : "", music.arp ? "ARP" : "keys", seq.rows(), seq.voices(), peakUs,
           overruns, seq.stats().overflow, usbDrops);
  say(buffer);
}
void key(Midi m) {
  music.key(m, selected);
}
void cmd(char c) {
  auto t = seq.transport();
  Target target{selected, seq.head(selected).slot};
  auto when = t.playing ? When::NextBar : When::Now;
  Result r;
  if (std::strchr(" abfp!", c)) music.manual();
  if (c >= '1' && c <= '8') {
    if (last) key(Midi::note(last, 0, selected));
    last = 0;
    selected = c - '1';
    if (music.arp) music.arp = selected + 1;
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
    else {
      r = seq.overdub(selected);
      if (r) music.manual();
    }
  } else if (c == 'u')
    r = seq.undo(target);
  else if (c == 'c') {
    r = seq.capture(target);
    if (r) music.manual();
  } else if (c == 'o')
    seq.markOne();
  else if (c == '!') {
    music.command("panic");
    last = 0;
  } else if (c == 'p') {
    if (last) {
      key(Midi::note(last, 0, selected));
      last = 0;
    }
    music.arp = music.arp ? 0 : selected + 1;
  } else if (c == 'j') {
    last = 0;
    music.load(1, true);
  } else if (c == '?')
    say("\r\nNight Train  /  j restart show   SPACE run-stop   +/- tempo   1..8 track   m mute\r\na b "
        "f scenes   o mark "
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
// Single-byte console stays usable. Only @ starts a request/reply line.
struct Console {
  bool framed = false, bad = false;
  unsigned n = 0;
  char line[192], reply[1024];
  void consume(char c) {
    if (!framed) {
      if (c == '@') {
        framed = true;
        n = 0;
        bad = false;
      } else if (c)
        cmd(c);
      return;
    }
    if (c == '\r') return;
    if (c != '\n') {
      if (c < ' ' || n >= sizeof line - 1)
        bad = true;
      else
        line[n++] = c;
      return;
    }
    framed = false;
    line[n] = 0;
    if (bad)
      std::strcpy(reply, "ERR");
    else if (!std::strcmp(line, "status"))
      music.status(reply, sizeof reply, train::Engine::Events::read(audioPeak), peakUs, overruns,
                   usbDrops, engine.overflow, train::under);
    else
      music.dispatch(line, reply, sizeof reply);
    tud_cdc_write_str(reply);
    tud_cdc_write_char('\n');
  }
} console;
} // namespace
int main() {
  gpio_init(PICO_DEFAULT_LED_PIN);
  gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
  tusb_init();
  music.load(1, true);
  multicore_launch_core1(render);
  uint64_t next = time_us_64();
  while (true) {
    tud_task();
    if (!tud_cdc_connected()) console.framed = false;
    for (unsigned i = 0; i < 64 && tud_cdc_connected() && tud_cdc_available() &&
                         tud_cdc_write_available() > sizeof console.reply;
         ++i)
      console.consume(char(tud_cdc_read_char()));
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
      engine.tick();
      __sev();
      auto elapsed = time_us_32() - start;
      if (elapsed > peakUs) peakUs = elapsed;
      auto t = seq.transport();
      gpio_put(PICO_DEFAULT_LED_PIN, t.playing && t.position % beat < beat / 7);
    }
  }
}
