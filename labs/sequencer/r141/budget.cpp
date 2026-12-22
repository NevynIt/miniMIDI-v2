// Compile only. No device, media, tracing arrays or bench dependencies.
#include "deck.hpp"
using namespace reel;
struct NoMonitor {
  void start() {}
  void end(bool) {}
  void collect(unsigned, bool, Frame *, const r120::Stereo &) {}
};
extern "C" bool perform(Deck &d, int command) {
  NoMonitor out;
  return d.cycle(command, 10000, {}, out);
}
extern "C" {
// Overlapping measurements. Only state is the full resident size.
unsigned char state[sizeof(Deck)];
unsigned char fifo[sizeof(Stream)];
unsigned char link[sizeof(LinkBuffer)];
unsigned char rack[sizeof(Rack)];
unsigned char band[sizeof(Band)];
}
