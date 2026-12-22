// A simulated USB class driver swaps with a screen at the same project keys.
// No physical devices. Keep each role distinct even when using one USB unit.
#include "adapters.hpp"
#include "patch.hpp"
#include "rack.hpp"
#include <cassert>
#include <cstdio>

struct Rig {
  mm159::Rack<6, 4> rack;
  int advance(apc::Frame f) {
    int peak = 0;
    assert(f >= rack.frame());
    while (rack.frame() < f) {
      mm159::Sample lr[96];
      unsigned n = unsigned(std::min<apc::Frame>(48, f - rack.frame()));
      rack.render(lr, n);
      for (unsigned i = 0; i < 2 * n; ++i)
        peak = std::max(peak, std::abs(int(lr[i])));
    }
    return peak;
  }
  int voices[17]{}, lights = 0;
  bool blocked = false;
  static bool music(void *p, r158::Byte slot, const r158::Event &e) {
    auto &r = *static_cast<Rig *>(p);
    r.advance(e.time);
    if (r.rack.send({e.time, slot, e.status, e.a, e.b}) != mm159::Status::ok)
      return false;
    if (e.status == 144 && e.b)
      ++r.voices[slot];
    else if (e.status == 128 || e.status == 144)
      --r.voices[slot];
    return r.voices[slot] >= 0;
  }
  static bool lamp(void *p, const r158::Event &e) {
    auto &r = *static_cast<Rig *>(p);
    if (r.blocked)
      return false;
    uint8_t bytes[4];
    assert(r158::packet(1, e, bytes) && bytes[0] == 0x19);
    ++r.lights;
    return true;
  }
  // This small graph exercise routes dry notes and pedal. See band.hpp for
  // pitch inserts and timed previews. Instrument admission belongs to R164.
  static void send(void *p, const apc::Event &e) {
    auto &r = *static_cast<Rig *>(p);
    assert(e.path != apc::Path::Preview && !e.inserts);
    constexpr uint8_t slots[] = {10, 2, 1, 3, 4, 5, 6, 7};
    for (int i = 0; i < 8; ++i)
      if ((e.wet | e.dry) & (1 << i))
        assert(r.graph.play(slots[i], {e.frame, e.status, e.a, e.b}) ==
               r158::Code::Ok);
  }
  apc::Project<2> project;
  apc::Surface surface{project, 48000, send, this};
  apc::Link link{surface, 101, 102};
  r158::Graph graph{{this, music,
                     [](void *p, r158::Key key, const r158::Event &e) {
                       return static_cast<Rig *>(p)->link.stage(key, e);
                     },
                     [](void *p, r158::Key key, r158::Frame f) {
                       static_cast<Rig *>(p)->link.retire(key, f);
                     }}};
  r158::Ticket keys{}, panel{};
  void attach(r158::Path path, apc::Frame f) {
    keys = {};
    panel = {};
    assert(graph.attach({101, r158::Panel, path}, {}, keys) == r158::Code::Ok);
    assert(graph.attach({102, r158::Panel | r158::MidiOut, path}, {this, lamp},
                        panel) == r158::Code::Ok);
    if (!surface.connected())
      assert(surface.connect(f));
  }
  void input(int cable, apc::Frame f, int status, int n, int v) {
    uint8_t bytes[4];
    assert(r158::packet(cable, {f, uint8_t(status), uint8_t(n), uint8_t(v)},
                        bytes));
    assert(r158::incoming(graph, cable ? panel : keys, cable, f, bytes) ==
           r158::Code::Ok);
    assert(link.drain());
  }
  void detach(apc::Frame f) {
    assert(graph.detach(panel, f) == r158::Code::Ok && link.drain());
    assert(graph.detach(keys, f) == r158::Code::Ok && link.drain());
  }
};
int main() {
  static Rig r;
  r.project.song.midi.wet[0] = 4;
  r.project.song.midi.wet[4] = 1;
  assert(r.rack.load(10, mm159::Sound::Kit) == mm159::Status::ok);
  r.attach(r158::Path::UsbHost, 0);
  auto patch = r.graph.patch();
  patch.enabled |= r158::bit(10);
  assert(r.graph.apply(patch) == r158::Code::Ok);
  apc::Feedback image;
  r.blocked = true;
  assert(!r.link.paint(r.graph, r.panel, 0, image));
  r.blocked = false;
  assert(r.link.paint(r.graph, r.panel, 0, image) == 55);
  r.input(0, 10, 144, 63, 100);
  int keys = r.advance(2400);
  assert(keys > 0);
  r.input(1, 2400, 144, 98, 127);
  r.input(1, 2401, 128, 98, 0);
  r.input(1, 2402, 144, 37, 127);
  r.input(1, 2403, 128, 37, 0);
  r.input(1, 2404, 144, 16, 127);
  assert(r.voices[1] == 1 && r.voices[10] == 1);
  auto old = r.keys;
  r.detach(4800);
  assert(!r.voices[1] && !r.voices[10]);
  r.attach(r158::Path::Virtual, 24000);
  assert(r.link.paint(r.graph, r.panel, 24000, image) == 55);
  assert(r.graph.receive(old, {24001, 144, 60, 90}) == r158::Code::Stale);
  r.input(0, 24002, 144, 36, 90);
  assert(r.voices[10] == 1 && r.surface.panel.page == live::Play);
  int kit = r.advance(28800);
  assert(kit > 0);
  r.detach(28800);
  r.advance(96000);
  assert(!r.rack.demand().voices && !r.advance(97000));
  printf("R159 stereo peaks %d/%d, final voices 0, silent tail\n", keys, kit);
  assert(!r.voices[10]);
  printf("R158 USB packet replay to screen, slots 1/10 released, stale "
         "rejected, %d lamp sends\n",
         r.lights);
}
