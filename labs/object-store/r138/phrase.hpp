#pragma once
#include "audio.hpp"
#include "storage.hpp"
namespace files {
// Same four-key digital check on native, PiZero and Alpha. No physical output.
struct Phrase {
  r134::Reader reader;
  r134::Slot slot;
  r134::Stage stage;
  Sampler stream;
  unsigned pages{}, peak{}, crc{}, miss{}, error{};
  template <class Sink> bool play(Store &v, Sink save) {
    stage = {};
    pages = peak = miss = 0;
    crc = ~0u;
    if (!stream.bind(v))
      return false;
    auto io = stream.io();
    auto e = slot.prepare(reader, io, tide::patch, 0, 1);
    error = unsigned(e);
    if (e != r134::Error::ok || !stage.activate(slot, 1))
      return false;
    constexpr unsigned keys[] = {60, 64, 67, 72};
    int16_t l[48], r[48];
    uint8_t buf[r134::Chunk];
    for (unsigned i = 0; i < 1600; i++) {
      if (i % 400 == 0)
        stage.note(keys[i / 400], 105);
      if (i % 400 == 288)
        stage.off(keys[i / 400]);
      while (slot.player.request()) {
        auto q = slot.player.cache.request;
        if (!slot.s.read(io, q, buf) || !slot.supply(1, q, buf))
          return false;
        ++pages;
      }
      stage.render48(l, r);
      int16_t interleaved[96];
      for (unsigned j = 0; j < 48; j++) {
        interleaved[2 * j] = l[j];
        interleaved[2 * j + 1] = r[j];
        peak = std::max(
            peak, unsigned(std::max(std::abs(int(l[j])), std::abs(int(r[j])))));
      }
      crc = samples::update(crc, reinterpret_cast<uint8_t *>(interleaved),
                            sizeof interleaved);
      save(interleaved, sizeof interleaved);
      if (!v.dev->poll())
        return false;
    }
    stage.panic();
    crc = ~crc;
    miss = slot.player.stats.starved;
    return stream.close() && peak && peak < 32768 && !miss && pages;
  }
};
} // namespace files
