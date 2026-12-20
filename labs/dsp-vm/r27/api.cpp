// Fixed-size interface shared by the browser and the native test driver.
// A patch is committed as a whole at the next unrendered sample.
#include "api.hpp"
#include <optional>

using namespace undertow;
namespace {
std::optional<Machine> machine;
Row block[MaxPull];
} // namespace
extern "C" {
int reset_take(unsigned score, int glide) {
  if (score > Jump || (glide != 0 && glide != 1))
    return -1;
  machine.emplace(Score(score), glide != 0);
  return sizeof(Row) / sizeof(int16_t);
}
int patch_take(unsigned fs, unsigned fd, unsigned fw, unsigned ss, unsigned sd, unsigned sw,
               unsigned ts, unsigned td, unsigned tw, unsigned key, unsigned trig) {
  const Patch p{{fs, fd, fw}, {ss, sd, sw}, {ts, td, tw}, key, trig};
  if (!machine || !p.valid())
    return -1;
  machine->patch = p;
  return int(machine->cursor);
}
const Row *pull_take(unsigned n) {
  return machine && n <= MaxPull && machine->process({block, n}) ? block : nullptr;
}
int clipped() { return machine ? int(machine->clips) : -1; }
}
