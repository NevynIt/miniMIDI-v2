#include "support.hpp"
using namespace scope_demo;

namespace {
using Reader = Lane<std::int16_t>;
float loop[96000];
unsigned result;

// Integer triangle, one cycle in 1024 samples.
int triangle(unsigned f) {
  int i = f & 1023;
  return i < 256 ? i : i < 768 ? 512 - i : i - 1024;
}

// The low part never reads storage. The upper part needs a complete page.
void beat(unsigned index, const std::int16_t *page) {
  constexpr unsigned step[] = {10, 12, 15, 12};
  for (unsigned block = 0; block < 750; ++block) {
    Pcm pcm{};
    for (unsigned i = 0; i < 32; ++i) {
      unsigned f = 32 * block + i;
      int bass = triangle(f * step[index] / 4) * 20;
      int lead = page ? page[(f * step[index]) & 1023] : 0;
      pcm.sample[i] = bass + lead;
    }
    for (unsigned i = 0; i < 32; ++i) {
      unsigned f = 32 * block + i;
      float attack = f < 192 ? f / 192.f : 1.f;
      float fade = (23999 - f) / 24000.f;
      loop[index * 24000 + f] =
          pcm.sample[i] * (attack * fade * fade / 32768.f);
    }
  }
}

// Simulated adapter returns once, after it has stopped touching memory.
Status retire(Reader &lane, Reader::Request req, Reader::Ticket echo,
              unsigned mode) {
  if (mode == 2)
    return lane.fail(echo);
  unsigned bytes = req.bytes - (mode == 1 ? 2 : 0);
  for (unsigned i = 0; i < bytes / 2; ++i)
    req.data[i] = triangle(i) * 36;
  return lane.finish(echo, bytes);
}
} // namespace

extern "C" unsigned outcome() { return result; }
extern "C" float *render(unsigned mode) {
  if (mode > 2)
    return nullptr;
  alignas(64) std::int16_t page[1024]{};
  Reader lane(page, sizeof page);
  Reader::Ticket t, echo;
  Reader::Request req{};
  if (lane.submit(0, sizeof page, t) != Status::accepted ||
      lane.start(req, echo) != Status::ok)
    return nullptr;
  beat(0, nullptr);
  beat(1, nullptr);
  if (retire(lane, req, echo, mode) != Status::ok)
    return nullptr;
  Reader::Ready ready{};
  const auto status = lane.poll(t, ready);
  if (status == Status::ok && ready.bytes == sizeof page)
    result = 0;
  else if (status == Status::failed && !ready.data && !ready.bytes)
    result = mode;
  else
    return nullptr;
  beat(2, ready.data);
  beat(3, ready.data);
  return loop;
}
