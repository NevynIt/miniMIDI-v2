// miniMIDI USB descriptor lab external engine. Only init allocates.
#include "engine.hpp"
#include "dsp/rack.hpp"
#if DSP_USB_RAM
extern "C" {
void *__dso_handle = nullptr;
}
#endif
namespace engine {
namespace {
constexpr uint8_t package[] = {
#include "rack.inc"
};
dsp::Rack rack(rate);
bool used[channels];
static_assert(std::is_same_v<dsp::Sample, int16_t> && DSP_PHASE_BITS == 32);
} // namespace
bool init() {
  if (!rack.loadPackage(package))
    return false;
  for (int c = 0; c < channels; ++c) {
    used[c] = rack.inputBus[c] >= 0;
    for (auto &p : rack.parts)
      used[c] |= p.vm->program().inputs > c;
  }
  return true;
}
void reset() { rack.reset(); }
bool process(Input in, Output out, Events midi) {
  using E = dsp::Event;
  E events[maxEvents];
  unsigned count = 0;
  if (midi.size() > maxEvents)
    return false;
  for (auto m : midi) {
    int type;
    if (m.cin == 8 || (m.cin == 9 && !m.data2))
      type = E::Off;
    else if (m.cin == 9)
      type = E::On;
    else if (m.cin == 11)
      type = E::CC;
    else
      continue;
    if (m.data1 < 128 && m.data2 < 128)
      events[count++] = {0,       type,   m.port, 1 + (m.status & 15),
                         m.data1, m.data2};
  }
  const int16_t *lanes[dsp::Channels] = {};
  int16_t samples[channels][frames];
  for (int c = 0; c < channels; ++c)
    if (used[c]) {
      lanes[c] = samples[c];
      for (int i = 0; i < frames; ++i)
        samples[c][i] = in[i].sample[c];
    }
  if (!rack.begin(frames, nullptr, {events, count}, lanes) || !rack.run())
    return false;
  for (int c = 0; c < channels; ++c) {
    int32_t mix[frames] = {};
    if (rack.outputBus[c] >= 0)
      std::copy_n(rack.shared[rack.outputBus[c]].data(), frames, mix);
    for (auto &p : rack.parts) {
      auto outputs = p.vm->program().outputs;
      int lane = outputs == 1 ? 0 : c;
      if (!p.mix || p.disabled || lane >= outputs)
        continue;
      auto *ptr = p.vm->buffer(dsp::Output + lane).data;
      for (int i = 0; i < frames; ++i)
        mix[i] += ptr[i];
    }
    for (int i = 0; i < frames; ++i)
      out[i].sample[c] = dsp::saturate(mix[i]);
  }
  return true;
}
} // namespace engine
