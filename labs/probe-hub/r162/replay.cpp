// A HAT is a distinct external MIDI input. The rack only sees neutral cables.
// All rendered samples stay in memory. No platform I/O in this executable.
#include "panel.hpp"
#include "rack_adapter.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
using namespace hat;

struct Wire {
  Byte ram[240 * 240 * 2]{}, keys = 0;
  unsigned rows = 0, frames = 0, init = 0;
  bool fault = false, lit = false;
  bool supports(Mode m, unsigned reserved) {
    return m == Mode::RpExpander && !(reserved & rpAdapter.mask());
  }
  bool open(Mode) { return true; }
  bool reset(bool high) {
    assert(init < 3 && high == (init != 1));
    ++init;
    return true;
  }
  bool light(bool on) {
    assert(frames);
    lit = on;
    return true;
  }
  bool read(Byte &m) {
    m = keys;
    return !fault;
  }
  void close() {
    lit = false;
    init = rows = 0;
  }
  bool command(Byte cmd, const Byte *p, unsigned n) {
    if (init < 8) {
      const Byte sequence[] = {0x11, 0x36, 0x3a, 0x21, 0x29};
      assert(init >= 3 && cmd == sequence[init - 3]);
      if (cmd == 0x36)
        assert(n == 1 && *p == 0x70);
      if (cmd == 0x3a)
        assert(n == 1 && *p == 5);
      ++init;
    } else if (cmd == 0x2a)
      assert(n == 4 && !p[0] && !p[1] && !p[2] && p[3] == 239);
    else if (cmd == 0x2b)
      assert(n == 4 && !p[0] && p[1] == rows && !p[2] && p[3] == rows + 3);
    else {
      assert(cmd == 0x2c && n == 1920 && rows <= 236);
      std::memcpy(ram + 480 * rows, p, n);
      rows += 4;
      if (rows == 240) {
        rows = 0;
        ++frames;
      }
    }
    return true;
  }
  void capture(const char *file) {
    assert(lit && !rows);
    FILE *f = std::fopen(file, "wb");
    assert(f && fwrite(ram, 1, sizeof ram, f) == sizeof ram);
    fclose(f);
  }
};
struct Band {
  r158::RackAdapter<6, 1> audio;
  r158::Graph graph{audio.player(), mm159::Rate};
  r158::Graph::Audio scratch{};
  r158::Ticket keys{}, src{}, dst{};
  State applied{};
  unsigned peak = 0, hash = 2166136261u, edits = 0, notes = 0;
  Action edit{};
  static bool digital(void *ptr, Frame, unsigned n, const int16_t *samples) {
    auto &b = *static_cast<Band *>(ptr);
    for (unsigned i = 0; i < 2 * n; i++) {
      int sample = samples[i];
      b.hash = (b.hash ^ uint16_t(sample)) * 16777619u;
      b.peak = std::max(b.peak, unsigned(std::abs(sample)));
      if (!b.applied.sound)
        assert(!sample);
    }
    return true;
  }
  void init() {
    using namespace r158;
    Project p;
    auto hat = p.add(162, Keys);
    auto input = p.add(1, Capture), out = p.add(2, Playback);
    assert(p.stereo(input, out) && graph.apply(p) == Code::Ok);
    assert(graph.attach({162, Keys, Path::Board}, {}, keys) == Code::Ok);
    assert(graph.attach({1, Capture}, audio.capture(), src) == Code::Ok);
    assert(graph.attach({2, Playback}, {this, nullptr, nullptr, digital},
                        dst) == Code::Ok);
    assert(graph.panic(0) == Code::Ok);
    for (int i = 0; i < 16; i++)
      applied.routes[i] = p.port[hat].in.cables[i];
    applied.enabled = p.enabled;
    applied.hits = 0xa21a1d2b;
  }
  static bool dispatch(void *ptr, Action a) {
    using r158::Code;
    Band &b = *static_cast<Band *>(ptr);
    auto &s = b.applied;
    assert(b.audio.rack.frame() == a.frame);
    static const char *names[] = {"MIDI",  "SOUND", "RUN",
                                  "PANIC", "BEGIN", "END"};
    std::printf("%llu %s %u %u %u\n", (unsigned long long)a.frame,
                names[a.kind], a.a, a.b, a.c);
    switch (a.kind) {
    case Sound:
      if (a.a) {
        if (b.graph.resume(a.frame) != Code::Ok)
          return false;
        s.sound = true;
        s.panic = false;
        break;
      }
      [[fallthrough]];
    case Panic:
      assert(b.graph.panic(a.frame) == Code::Ok);
      s.sound = false;
      if (a.kind == Panic) {
        s.panic = true;
        s.running = false;
      }
      break;
    case Transport:
      s.running = a.a;
      break;
    case EditBegin:
      b.edit = a;
      ++b.edits;
      s.hits ^= 1u << a.c;
      break;
    case EditEnd:
      assert(b.edits == 1 && a.a == b.edit.a && a.b == b.edit.b &&
             a.c == b.edit.c);
      b.edits = 0;
      break;
    case Midi:
      if (a.a >= 0x90)
        ++b.notes;
      return b.graph.receive(b.keys, {a.frame, a.a, a.b, a.c}) == Code::Ok;
    }
    return true;
  }
} band;
Surface ui(mm159::Rate, Band::dispatch, &band);
Panel<Wire> panel;
auto &wire = panel.bus;
auto &s = band.applied;
static_assert(mm159::Rate == 48000);
void tick(Byte keys, unsigned ms = 13) {
  wire.keys = keys;
  while (ms--) {
    auto t = band.audio.rack.frame();
    panel.tick(ui, t, uint32_t(t / 48), s);
    assert(band.audio.render(band.graph, 48, band.scratch) == r158::Code::Ok);
  }
}
void tap(Byte k) {
  tick(k);
  tick(0);
}
void capture(const char *file, Byte mask = 0) {
  tick(mask, 125);
  wire.capture(file);
}
int main() {
  band.init();
  assert(panel.start(Mode::Off) == Result::Headless);
  tap(K1);
  assert(!s.sound && !wire.init);
  assert(panel.start(Mode::RpExpander, bus) == Result::Conflict);
  assert(panel.start(Mode::RpExpander, sd | j2 | hdmi) == Result::Ready);
  tick(K1, 600); // held during connection
  assert(!s.sound && !band.peak);
  tick(0);
  tap(Center);
  tick(K1, 6);
  tick(0);
  assert(!s.sound && !band.notes);
  capture("start.rgb");
  unsigned first = wire.frames;
  tick(0, 125);
  assert(wire.frames == first);
  tap(K1);
  tick(Center);
  assert(s.sound && band.graph.held() == 1 && band.peak);
  capture("play.rgb", Center);
  tick(Center | Right);
  tick(Center);
  tick(Center | Down);
  tick(Center);
  tick(Center | Right);
  tick(0);
  assert(!band.graph.held() && ui.screen(s).channel == 1);
  assert(band.audio.rack.enable(2) == mm159::Status::memory);
  assert(band.audio.rack.applied(1) && !band.audio.rack.applied(2));
  std::strcpy(s.message, "NO FREE SLOT PAGE");
  capture("refusal.rgb");
  s.message[0] = 0;
  tap(Left);
  tap(Down);
  tap(Left);
  assert(ui.screen(s).cursor == 31 && !s.running);
  s.step = 3;
  tap(K2);
  tick(Center);
  assert(s.running && band.edits == 1 && band.edit.c == 3);
  for (Byte step : {3, 4, 7, 8, 29, 31, 0, 13}) {
    s.step = step;
    tick(Center);
    auto v = ui.screen(s);
    assert(v.first == step / 4 * 4 && v.cursor == step && v.view == Steps &&
           v.channel == 0);
    std::printf("HEAD %d FIRST %d CELL %d\n", step + 1, v.first + 1,
                v.cursor - v.first + 1);
    if (step == 4)
      capture("follow.rgb", Center);
  }
  s.lane = 1;
  s.clip = 2;
  tick(Center | Down);
  tick(0);
  assert(!band.edits && ui.screen(s).view == Overview);
  for (int i = 0; i < 32; i++) {
    s.step = i;
    assert(ui.screen(s).first == 0 && ui.screen(s).cursor == i);
  }
  capture("pattern.rgb");
  tap(K2);
  assert(!s.running && ui.screen(s).cursor == 31);
  tap(Right);
  assert(ui.screen(s).cursor == 0);
  tap(Down);
  tick(Center);
  assert(band.graph.held() == 1);
  tick(Center | K3 | K1);
  assert(s.panic && !s.sound && !band.graph.held());
  band.peak = 0;
  capture("panic.rgb");
  assert(!band.peak);
  tap(K1);
  tick(Center);
  assert(band.peak && band.graph.held() == 1);
  wire.fault = true;
  tick(Center);
  assert(!band.graph.held() && !wire.lit && panel.state == Result::Failed);
  wire.fault = false;
  assert(panel.start(Mode::RpExpander) == Result::Ready);
  tick(Center, 600);
  assert(!band.graph.held());
  tick(0);
  tick(Center);
  assert(band.graph.held() == 1);
  tick(Center | K1);
  tick(0);
  assert(!s.sound && !band.graph.held());
  panel.stop(ui, band.audio.rack.frame());
  assert(!band.audio.refused && !band.graph.stats().xruns && !wire.lit);
  std::printf("48k stereo S16 frames=%llu hash=%08x notes=%u recovery_peak=%u "
              "held=0 xruns=0\n",
              (unsigned long long)band.audio.rack.frame(), band.hash,
              band.notes, band.peak);
  std::printf("Surface=%zu State=%zu Display=%zu\n", sizeof ui, sizeof s,
              sizeof panel.display);
}
