#include "rack.hpp"
#include <cstdio>
using namespace mm159;
static Rack<6, 4> rack;
int main() {
  Sample output[96];
  if (rack.configure(1, 2, 4) != Status::ok || rack.load(10, Sound::Kit) != Status::ok)
    return 1;
  rack.send({0, 1, 0x90, 60, 92});
  rack.render(output, 48);
  auto result = rack.load(1, Sound::Cascade);
  if (result != Status::ok) {
    std::puts(reason(result));
    return 2;
  }
  rack.send({48, 1, 0x90, 67, 103});
  rack.send({48, 10, 0x90, 36, 110});
  for (int n = 0; n < 200; ++n)
    rack.render(output, 48);
  for (auto key : {60, 67})
    rack.send({rack.frame(), 1, 0x80, uint8_t(key), 0});
  rack.send({rack.frame(), 10, 0x80, 36, 0});
  for (int n = 0; n < 100; ++n)
    rack.render(output, 48);
  auto d = rack.demand();
  std::printf("pages %u voices %u bytes %u\n", d.pages, d.voices, unsigned(d.reservedBytes));
  return d.pages != 2 || d.voices;
}
