// Same callback surface for an attached class driver and a virtual performance.
// No device is opened. Use a named slot and feed its absolute frame to R159.
#include "adapters.hpp"
#include "project.hpp"
#include <cassert>
#include <cstdio>

using namespace r158;
struct PlayerExample {
  static bool music(void *, Byte slot, const Event &e) {
    // R159 adapter may call rack.send({e.time,slot,e.status,e.a,e.b})
    // here after advancing the rack to this frame.
    std::printf("%llu slot %u %02x %u %u\n", (unsigned long long)e.time, slot, e.status, e.a, e.b);
    return true;
  }
  static Code admit(void *, Mask slots, Mask effects) {
    if (effects)
      return Code::Unsupported;
    return slots & ~(bit(1) | bit(10)) ? Code::Memory : Code::Ok;
  }
};
static Graph graph({nullptr, PlayerExample::music, nullptr, nullptr, nullptr, nullptr,
                    PlayerExample::admit});
static Project scene;
static Byte section[maxBytes];

int main() {
  Ticket keys{}, pads{};
  assert(graph.attach({101, Keys, Path::Virtual}, {}, keys) == Code::Ok);
  assert(graph.attach({102, Keys, Path::UsbHost}, {}, pads) == Code::Ok);
  scene = graph.patch();
  scene.enabled |= bit(10);
  auto &in = scene.port[scene.find(101)].in;
  in.cables[2] = bit(1); // channel 3 plays the first instrument
  in.system = bit(16);   // separate clock input
  assert(graph.apply(scene) == Code::Ok);
  unsigned n = save(graph.patch(), section, sizeof section);
  assert(n && load(section, n, scene) == Code::Ok);
  assert(graph.receive(keys, {0, 0x92, 64, 96}) == Code::Ok);
  assert(graph.receive(keys, {1200, 0xf8, 0, 0}) == Code::Ok);
  Byte kick[4] = {0x19, 0x99, 36, 110}; // second USB cable, channel 10
  assert(incoming(graph, pads, 1, 2400, kick) == Code::Ok);
  assert(graph.detach(keys, 3600) == Code::Ok);
  assert(graph.held() == 1);
  assert(graph.receive(pads, {4800, 0x99, 36, 0}) == Code::Ok);
  assert(graph.attach({101, Keys, Path::Din}, {}, keys) == Code::Ok);
  assert(graph.receive(keys, {6000, 0x92, 67, 103}) == Code::Ok);
  assert(graph.detach(keys, 7200) == Code::Ok);
  assert(!graph.held());
  std::printf("saved %u bytes, %u disconnect releases\n", n, unsigned(graph.stats().releases));
}
