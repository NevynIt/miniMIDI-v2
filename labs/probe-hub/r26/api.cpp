#include <initializer_list>
#include "route.hpp"
#include "analysis.hpp"

using namespace inspect;
namespace {
Engine engine;
Take take;
Analysis analysis;
bool valid;
static_assert(sizeof(Event) == 16);
} // namespace

extern "C" {
int capture(unsigned first, unsigned count, unsigned link, unsigned lane, unsigned port, unsigned gain,
            unsigned flood) {
  valid = false;
  if (count < 64 || count > MaxSamples || (count & (count - 1)) || first > Duration - count ||
      link >= unsigned(Link::Count) || lane >= unsigned(Lane::Count) || port >= unsigned(Port::Count) ||
      gain < 1 || gain > 8 || flood > 1)
    return 0;
  if (!take.arm({first, count, Link(link), Lane(lane), Port(port)}))
    return 0;
  engine.reset(gain, flood != 0);
  while (engine.rig.slot * Block < first + count)
    engine.step(engine.rig.slot * Block + Block <= first ? nullptr : &take);
  valid = take.finish() && analysis.measure(take);
  return valid;
}
const Point *points() { return valid ? take.points : nullptr; }
const Event *events() { return valid ? take.events : nullptr; }
unsigned rows() { return valid ? take.used : 0; }
unsigned drops() { return valid ? take.lost : 0; }
const Summary *levels() { return valid ? &analysis.summary : nullptr; }
const float *bins(unsigned channel) { return valid && channel < 2 ? analysis.amplitude[channel] : nullptr; }
unsigned retained() { return sizeof(Take); }

#ifdef R26_TIMING
// One identical state at the entrance to each timed region.
static Engine checkpoint;
static Take *observer;
constexpr unsigned initial = 174144; // 5442 blocks
void warm(unsigned flood) {
  checkpoint.reset(4, flood != 0);
  while (checkpoint.rig.slot * Block < initial)
    checkpoint.step(nullptr);
}
int begin_run(unsigned enabled) {
  valid = false;
  engine = checkpoint;
  observer = enabled ? &take : nullptr;
  return !enabled || take.arm({initial, MaxSamples, Link::Mix, Lane::Colour, Port::All});
}
void tick() { engine.step(observer); }
// Negative control only. Keep the two FFTs outside the normal tick.
int analyze() {
  valid = observer && analysis.measure(take);
  return valid && analysis.summary.clips > 0;
}
unsigned digest() { return engine.checksum; }
int complete() {
  // Read every captured point outside the clock so the compiler must retain it.
  if (!observer)
    return 0;
  if (!take.finish() || take.written != MaxSamples)
    return -1;
  uint32_t h = 0;
  for (auto &p : take.points)
    for (int v : {int(p.dry), int(p.wet), int(p.target), int(p.read), p.raw})
      h = h * 31 + unsigned(v);
  for (unsigned i = 0; i < take.used; ++i) {
    auto e = take.events[i];
    for (unsigned v : {e.frame, e.origin, unsigned(e.port), unsigned(e.order), unsigned(e.status),
                       unsigned(e.key), unsigned(e.value)})
      h = h * 31 + v;
  }
  return int((h ^ take.lost) & 0x7fffffffu);
}
#endif
}
