#include "support.hpp"
using namespace bench;
using namespace minimidi::native;

MINIMIDI_JOB_V1(preview, Synth, pb)

namespace {
float audio[96000];
unsigned trace[4];
struct alignas(64) Context {
  Synth job;
};

// The executable is statically linked. Stage only the read-only setup bytes.
#ifdef __EMSCRIPTEN__
constexpr Target target{2, 2, 1};
#else
constexpr Target target{1, 1, 1};
#endif
constexpr Symbol helper[] = {{1, 10}};
constexpr Symbol entries[] = {{2, 20}, {3, 21}, {4, 22}};
constexpr Import needs[] = {{{1, 10}, false}};
constexpr Module modules[] = {{target, Binding::direct, helper, {}},
                              {target, Binding::direct, entries, needs}};
} // namespace

extern "C" unsigned maskAt(unsigned beat) { return beat < 4 ? trace[beat] : 0; }
extern "C" float *render(unsigned mode) {
  if (mode > 2)
    return nullptr;
  // Frequencies at 48 kHz are 187.5, 375 and 562.5 Hz.
  constexpr unsigned char steps[] = {1, 2, 3};
  alignas(64) unsigned char memory[2048];
  constexpr Word plan = 100 + target.machine;
  Pool pool{target, plan, 0x10000, sizeof memory, memory};
  Image bank{target, plan, pool.base, 64, steps};
  Slot slot;
  if (admit<Synth, 3>(modules, pool, bank, 3) != Error::ok ||
      slot.stage(pool, bank) != Error::ok)
    return nullptr;
  Context voices[3];
  Voice::Setup setup[3]{};
  Instance rows[3]{};
  for (unsigned i = 0; i < 3; ++i) {
    setup[i] = {memory[i], 128};
    rows[i] = {&voices[i].job, &setup[i], preview_prepare, preview_stop};
  }
  if (slot.activate(rows) != Error::ok)
    return nullptr;
  constexpr unsigned routes[][4] = {{1, 2, 4, 2}, {1, 1, 1, 1}, {1, 3, 7, 3}};
  for (unsigned b = 0; b < 3000; ++b) {
    unsigned beat = b / 750;
    unsigned mask = routes[mode][beat];
    trace[beat] = mask;
    Pcm buses[3]{}, silent{};
    for (unsigned i = 0; i < 3; ++i) {
      Voice::Ports ports{(mask & (1u << i)) ? buses[i] : silent};
      if (preview_pb(&voices[i].job, b, &ports) != 0) {
        discard(ports.out);
        slot.stop();
        return nullptr;
      }
    }
    for (unsigned i = 0; i < 32; ++i) {
      unsigned f = (b % 750) * 32 + i;
      float attack = f < 192 ? f / 192.f : 1.f;
      float fade = (23999 - f) / 24000.f;
      int mix = buses[0].sample[i] + buses[1].sample[i] + buses[2].sample[i];
      audio[32 * b + i] = mix * (attack * fade * fade / 32768.f);
    }
  }
  slot.stop();
  return audio;
}
