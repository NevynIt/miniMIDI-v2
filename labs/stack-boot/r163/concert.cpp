// End-to-end R157/158/159 interoperability. Drivers see a simulated APC, hub
// and native audio receiver. Time belongs to the graph owner.
#define R163_REPLAY 1
#include "r157/patch.hpp"
#include "rp.cpp"
#include "runtime/rack.hpp"
#include <cstdio>
using namespace r163;
struct Fixture {
  const char *name;
  uint16_t vid, pid;
  unsigned hz;
  const char *source;
  bridge::Bytes config;
};
#include "captures.inc"
struct Rig {
  mm159::Rack<6, 4> rack;
  apc::Project<2> project;
  unsigned ons[17]{}, offs[17]{}, peak{};
  apc::Surface surface{project, 48000, send, this};
  apc::Link controller{surface, 101, 102};
  static void send(void *ctx, const apc::Event &e) {
    auto &r = *static_cast<Rig *>(ctx);
    constexpr Byte slots[] = {10, 2, 1, 3, 4, 5, 6, 7};
    for (unsigned i = 0; i < 8; i++)
      if ((e.wet | e.dry) & (1u << i))
        assert(r.graph.play(slots[i], {e.frame, e.status, e.a, e.b}) ==
               Code::Ok);
  }
  static bool music(void *ctx, Byte slot, const Event &e) {
    auto &r = *static_cast<Rig *>(ctx);
    if (e.status == 144 && e.b)
      r.ons[slot]++;
    else if (e.status == 128 || e.status == 144)
      r.offs[slot]++;
    return r.rack.send({e.time, slot, e.status, e.a, e.b}) == mm159::Status::ok;
  }
  Graph graph{{this, music,
               [](void *ctx, Key k, const Event &e) {
                 return static_cast<Rig *>(ctx)->controller.stage(k, e);
               },
               [](void *ctx, Key k, Frame f) {
                 static_cast<Rig *>(ctx)->controller.retire(k, f);
               }}};
  Ports ports{graph};
  Graph::Audio scratch;
  void start() {
    project.song.midi.wet[0] = 4;
    project.song.midi.wet[4] = 1;
    assert(rack.load(10, mm159::Sound::Kit) == mm159::Status::ok);
    ports.devices.context = this;
    ports.devices.notify = [](void *ctx, Key k, Frame f, Change c) {
      auto &r = *static_cast<Rig *>(ctx);
      if (!r.controller.owns(k))
        return;
      if (c == Change::Attach && !r.surface.connected())
        assert(r.surface.connect(f));
      assert(r.controller.drain());
    };
    assert(ports.start() && ports.enable(Host) == Code::Ok);
    tud_mount_cb();
    Ticket src;
    IO io{};
    io.user = this;
    io.pull = [](void *ctx, Frame f, unsigned n, int16_t *lr) {
      auto &r = *static_cast<Rig *>(ctx);
      assert(r.rack.frame() == f);
      r.rack.render(lr, n);
      for (unsigned i = 0; i < 2 * n; i++)
        r.peak = std::max(r.peak, unsigned(abs(int(lr[i]))));
      return true;
    };
    assert(graph.attach({99, Capture, Path::Virtual}, io, src) == Code::Ok);
    auto p = graph.patch();
    p.enabled |= bit(10);
    assert(p.stereo(p.find(99), p.find(ports.ids.toPC)) &&
           graph.apply(p) == Code::Ok);
    tusb_control_request_t alt{};
    alt.wIndex = 2;
    alt.wValue = 1;
    tud_audio_set_itf_cb(0, &alt);
    ports.sendPCM = true;
  }
  void add(unsigned a) {
    fake::vid[a] = 0x9e8;
    fake::pid[a] = 0x4e;
    fake::hubPort[a] = 3;
    alignas(4) Byte blob[sizeof cfg2];
    memcpy(blob, cfg2, sizeof cfg2);
    assert(tuh_enum_descriptor_configuration_cb(
        a, 0, reinterpret_cast<tusb_desc_configuration_t *>(blob)));
    tuh_mount_cb(a);
    auto &d = ports.devices;
    if (!ports.routes[0].choice.key) {
      assert(ports.assign(d.save(101, {epoch[a], 0}, true)) == Code::Ok);
      assert(ports.assign(d.save(102, {epoch[a], 2})) == Code::Ok);
    }
    ports.poll(rack.frame());
    apc::Feedback image;
    assert(controller.paint(graph, d.get(102)->port.ticket, rack.frame(),
                            image) == 55);
    assert(fake::tx[a - 1].size() == 55);
  }
  void advance(unsigned count) {
    for (unsigned i = 0; i < count; i++) {
      auto f = rack.frame();
      ports.poll(f);
      assert(graph.render(f, 48, scratch) == Code::Ok);
    }
    ports.poll(rack.frame());
  }
};
int main() {
  static Rig r;
  r.start();
  r.add(1);
  fake::rx[0] = {{9, 144, 63, 100},  {25, 144, 98, 127}, {24, 128, 98, 0},
                 {25, 144, 37, 127}, {24, 128, 37, 0},   {25, 144, 16, 127}};
  r.advance(100);
  assert(r.peak && r.ons[1] == 1 && r.ons[10] == 1);
  auto peak = r.peak;
  tuh_umount_cb(1);
  assert(r.offs[1] == 1 && r.offs[10] == 1 && !r.surface.connected());
  r.advance(400);
  r.add(2);
  fake::rx[1] = {{9, 144, 36, 90}};
  r.advance(100);
  assert(r.ons[10] == 2);
  tuh_umount_cb(2);
  r.advance(1400);
  r.peak = 0;
  r.advance(10);
  assert(!r.peak && !r.ports.errors && !r.rack.demand().voices &&
         fake::pcBytes == 2010 * 192);
  printf("R157 APC burst -> R158 -> R159 -> native sink, peak %u, %u B, 110 "
         "lamps, slots 1/10 released, silent tail\n",
         peak, fake::pcBytes);
}
