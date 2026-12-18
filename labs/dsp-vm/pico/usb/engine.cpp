// miniMIDI USB descriptor lab external engine. Only init allocates.
#include "engine.hpp"
#include "audio.hpp"
#include "dsp/rack.hpp"
#if DSP_TIDE
#include "tide.hpp"
#endif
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
bool used[channels], mono;
struct Packet {
  uint8_t bytes[4];
};
mm::Ring<Packet, 128> returned;
#if DSP_TIDE
tide::Player player;
void midiOut(int status, int a, int b) {
  Packet packet{
      {uint8_t(status >> 4), uint8_t(status), uint8_t(a), uint8_t(b)}};
  returned.push(&packet, 1);
}
#endif
static_assert(std::is_same_v<dsp::Sample, int16_t> && DSP_PHASE_BITS == 32);
} // namespace
bool receive(uint8_t *packet) {
  Packet next;
  if (!returned.pop(&next, 1))
    return false;
  std::copy_n(next.bytes, 4, packet);
  return true;
}
bool init() {
  if (!rack.loadPackage(package))
    return false;
#if DSP_TIDE
  if (rack.shared[5].size() != 3 || rack.parts.empty() ||
      rack.parts.front().vm->program().midiInputs() != 1)
    return false;
  player.reset();
#endif
  // Mono racks feed the same summed signal to every USB output.
  mono = std::none_of(rack.parts.begin(), rack.parts.end(), [](const auto &p) {
    return p.mix && p.vm->program().outputs > 1;
  });
  for (int c = 0; c < channels; ++c) {
    mono &= rack.outputBus[c] == rack.outputBus[0];
    used[c] = rack.inputBus[c] >= 0;
    for (auto &p : rack.parts)
      used[c] |= p.vm->program().inputs > c;
  }
  return true;
}
void reset() {
  rack.reset();
#if DSP_TIDE
  player.reset();
#endif
}
bool process(Input in, Output out, Events midi) {
  using E = dsp::Event;
  if (midi.size() > maxEvents)
    return false;
#if DSP_TIDE
  E events[tide::capacity];
  unsigned count = player.input(midi, rack, events, midiOut);
#else
  E events[maxEvents];
  unsigned count = 0;
  for (auto m : midi) {
    int length = dsp::midiLength(m.status);
    if (!length || m.cin == 4 || (length > 1 && m.data1 >= 128) ||
        (length > 2 && m.data2 >= 128))
      continue;
    events[count++] = {0,
                       E::Raw,
                       m.port,
                       1 + (m.status & 15),
                       length > 1 ? m.data1 : 0,
                       length > 2 ? m.data2 : 0,
                       double(m.status)};
  }
#endif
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
  for (auto &part : rack.parts) {
    auto &list = part.vm->outgoing;
    for (unsigned j = 0; j < list.count; ++j) {
      auto m = list.get(j);
      if (!m.valid(part.vm->program().midiOutputs()) || m.port > ports)
        continue;
#if DSP_TIDE
      player.observe(m);
#endif
      unsigned cin = m.status < 240    ? m.status >> 4
                     : m.status >= 248 ? 15
                     : m.length == 1   ? 5
                                       : m.length;
      Packet packet{
          {uint8_t(((m.port - 1) << 4) | cin), m.status, m.data1, m.data2}};
      returned.push(&packet, 1);
    }
  }
  for (int c = 0; c < channels; ++c) {
    if (mono && c) {
      for (auto &frame : out)
        frame.sample[c] = frame.sample[0];
      continue;
    }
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
#if DSP_TIDE
  player.finish(out);
#endif
  return true;
}
} // namespace engine
