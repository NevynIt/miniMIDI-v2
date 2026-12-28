#include "support.hpp"
using namespace preview;

namespace {
// Thirty blocks per page puts an exact page boundary on each half-second.
using Lead = Window<Sample, 32, 30, 3>;
float audio[96000];
unsigned outcomeCode;
unsigned credit[3000];

int triangle(unsigned phase) {
  int i = phase & 1023;
  return i < 256 ? i : i < 768 ? 512 - i : i - 1024;
}

// Generate a synthetic PCM file by absolute sample position.
bool deliver(Lead &stream, Transfer<Lead> &io) {
  constexpr unsigned step[] = {6, 8, 9, 8};
  auto &req = io.request;
  for (unsigned i = 0; i < req.bytes / 2; ++i) {
    unsigned f = unsigned(req.offset / 2) + i;
    req.data[i] = Sample(triangle((f % 24000) * step[f / 24000]) * 28);
  }
  return io.retire(stream) == Status::ok;
}
} // namespace
extern "C" unsigned outcome() { return outcomeCode; }
extern "C" unsigned readyAt(unsigned block) {
  return block < 3000 ? credit[block] : 0;
}
extern "C" float *render(unsigned mode) {
  if (mode > 2)
    return nullptr;
  Lead stream(0, 96000 * sizeof(Sample));
  Transfer<Lead> io;
  for (unsigned i = 0; i < 3; ++i)
    if (io.launch(stream) != Status::ok || !deliver(stream, io))
      return nullptr;
  if (stream.ready() != 90)
    return nullptr;

  // Delay just the page requested after consuming block 1439.
  constexpr unsigned delay[] = {0, 60, 61};
  unsigned due = 0;
  outcomeCode = 0;
  for (unsigned b = 0; b < 3000; ++b) {
    if (stream.pending() && b == due && !deliver(stream, io))
      return nullptr;
    credit[b] = stream.ready();
    if (b == 1500) {
      if (!credit[b]) {
        stream.close(); // Discard the late page after synchronized return.
        outcomeCode = 2;
      } else if (credit[b] == 30)
        outcomeCode = 1;
    }
    {
      const auto *lead = stream.front();
      if (!lead && outcomeCode != 2)
        return nullptr;
      for (unsigned i = 0; i < 32; ++i) {
        unsigned f = (b % 750) * 32 + i;
        int bass = triangle(f * 2) * 16;
        float attack = f < 192 ? f / 192.f : 1.f;
        float fade = (23999 - f) / 24000.f;
        audio[b * 32 + i] =
            (bass + (lead ? lead[i] : 0)) * (attack * fade * fade / 32768.f);
      }
    }
    if (credit[b] && !stream.advance())
      return nullptr;
    if (!stream.pending() && !stream.done() && stream.ready() <= 60) {
      auto status = io.launch(stream);
      if (status == Status::ok)
        due = b + 1 + (b == 1439 ? delay[mode] : 0);
      else if (status != Status::idle)
        return nullptr;
    }
  }
  return stream.done() ? audio : nullptr;
}
