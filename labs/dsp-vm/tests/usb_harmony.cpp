// Exercise the exact embedded DVR and USB adapter without opening a device.
#include "engine.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>

namespace engine {
bool receive(uint8_t *);
}
using namespace engine;
#define VERIFY(condition)                                                                          \
  do {                                                                                             \
    if (!(condition)) {                                                                            \
      std::fprintf(stderr, "Adapter check failed on line %d\n", __LINE__);                         \
      std::exit(1);                                                                                \
    }                                                                                              \
  } while (0)
int main() {
  VERIFY(init());
  reset();
  Frame in[frames]{}, out[frames]{};
  auto block = [&](std::initializer_list<Midi> events, std::initializer_list<int> notes) {
    VERIFY(process(in, out, events));
    std::array<uint8_t, 4> packet{};
    for (int key : notes) {
      VERIFY(receive(packet.data()));
      VERIFY(packet[0] == (key > 0 ? 9 : 8) && packet[1] == (key > 0 ? 144 : 128));
      VERIFY(packet[2] == std::abs(key) && packet[3] == (key > 0 ? 104 : 0));
    }
    VERIFY(!receive(packet.data()));
    for (auto &frame : out)
      VERIFY(frame.sample[0] == frame.sample[1]);
  };
  block({{1, 9, 144, 60, 104}}, {62, 66, 69});
  block({}, {});
  VERIFY(std::any_of(std::begin(out), std::end(out), [](auto f) { return f.sample[0] != 0; }));
  block({{1, 11, 176, 1, 127}}, {-66, 65});
  block({{1, 9, 144, 60, 0}}, {-62, -65, -69});
  for (int j = 0; j < 150; j++)
    block({}, {});
  for (auto &frame : out)
    VERIFY(frame.sample[0] == 0);
  reset();
  block({{1, 9, 144, 60, 104}, {1, 9, 144, 67, 104}}, {62, 66, 69, 73, 76});
  block({{1, 8, 128, 60, 0}, {1, 8, 128, 67, 0}}, {-62, -66, -69, -73, -76});
  reset();
  block({{1, 9, 144, 60, 104}, {1, 9, 144, 62, 104}}, {62, 66, 69, 64, 68, 71});
  block({{1, 11, 176, 1, 127}}, {-66, 65, -68, 67});
  block({{1, 8, 128, 60, 0}, {1, 8, 128, 62, 0}}, {-62, -65, -69, -64, -67, -71});
  std::puts("USB host fixture passed: one chord, mode change, velocity-zero off, stereo, tail, "
            "shared A4, six voices.");
}
