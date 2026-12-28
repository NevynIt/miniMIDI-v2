#pragma once
#include <minimidi/storage.hpp>

namespace preview {
using namespace minimidi::storage;
using Sample = std::int16_t;
using Mono = Window<Sample, 32, 32, 3>;
using Stereo = Window<Sample, 64, 16, 3>;
using Take = Window<const Sample, 32, 32, 3>;
using Peaks = Window<const std::uint8_t, 2, 256, 2>;

// For a full-page gap or one short page among the other resident pages.
// The caller supplies aggregate demand and worst service gap including guard.
template <class T, unsigned Width, unsigned Batch, unsigned Pages>
bool admit(const Window<T, Width, Batch, Pages> &w, unsigned memory,
           unsigned sustained, unsigned demand, unsigned gap,
           unsigned shortfall = 0) {
  constexpr unsigned headroom = (Pages - 1) * Batch;
  return !w.failed() && memory >= sizeof(w) && demand && demand <= sustained &&
         w.batchBytes <= 2048 && gap && shortfall < Batch &&
         shortfall < headroom && gap <= headroom - shortfall;
}

// One independent low-resolution peak per channel. 32768 maps to 255.
inline bool summarize(Peaks &peaks, const Sample *interleaved) noexcept {
  auto dst = peaks.front();
  if (!dst)
    return false;
  for (unsigned c = 0; c < 2; ++c) {
    int peak = 0;
    for (unsigned i = c; i < 64; i += 2) {
      int v = interleaved[i];
      if (v < 0)
        v = -v;
      if (v > peak)
        peak = v;
    }
    dst[c] = std::uint8_t(peak * 255 / 32768);
  }
  return peaks.advance();
}

template <class W> struct Transfer {
  typename W::Request request{};
  typename W::Ticket echo{};
  Status launch(W &stream) { return stream.start(request, echo); }
  Status retire(W &stream) { return stream.finish(echo, request.bytes); }
};
} // namespace preview
