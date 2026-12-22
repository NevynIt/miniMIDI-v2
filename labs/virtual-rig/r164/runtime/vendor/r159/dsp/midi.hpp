#pragma once
#include "numeric.hpp"
#include <cstring>
#include <vector>

namespace dsp {
// Local port numbers are one-based. Time is input metadata, never a request
// to schedule a generated note. Voice 0 delegates to the instrument.
constexpr int midiLength(unsigned status) {
  if (status < 0x80 || status > 0xff)
    return 0;
  if (status < 0xf0)
    return (status >> 5) == 6 ? 2 : 3;
  switch (status) {
  case 0xf1:
  case 0xf3:
    return 2;
  case 0xf2:
    return 3;
  case 0xf6:
  case 0xf7:
  case 0xf8:
  case 0xfa:
  case 0xfb:
  case 0xfc:
  case 0xfe:
  case 0xff:
    return 1;
  default:
    return 0;
  }
}
// Exact 7-bit input to unipolar signal, including saturated full scale.
inline Sample midiLevel(unsigned value) {
#if DSP_FIXED
  return saturate((Wide(value) * one + 63) / 127);
#else
  return Sample(value / 127.);
#endif
}
struct Message {
  uint8_t status = 0, data1 = 0, data2 = 0, length = 0;
  uint8_t port = 0, time = 0, voice = 0, invalid = 0;
  int channel() const { return status < 0xf0 ? 1 + (status & 15) : 0; }
  int kind() const { return status < 0xf0 ? status & 0xf0 : status; }
  bool attack() const { return kind() == 0x90 && data2; }
  bool release() const { return kind() == 0x80 || (kind() == 0x90 && !data2); }
  bool valid(unsigned ports) const {
    return port && port <= ports && !invalid && length && length == midiLength(status) &&
           data1 < 128 && data2 < 128 && voice <= 16 && (length >= 2 || !data1) &&
           (length >= 3 || !data2);
  }
  bool matches(unsigned type) const {
    return type == 1   ? attack() || release()
           : type == 2 ? attack()
           : type == 3 ? release()
                       : unsigned(kind()) == type;
  }
};
static_assert(sizeof(Message) == 8);
constexpr int MidiFields = 9;
#ifndef DSP_CORE_ONLY
struct MidiOrigin {
  int step = -1, pc = -1, frame = 0, input = -1, edit = -1;
  Message original{};
};
#endif
// Reserve from the same sample storage as an audio lane. Access the
// representation as bytes so even a float NaN payload round-trips exactly.
struct MidiBuffer {
  std::vector<Sample> storage;
  unsigned count = 0, dropped = 0;
#ifndef DSP_CORE_ONLY
  std::vector<MidiOrigin> origins;
#endif
  void reserve(unsigned records) {
    storage.resize(records * sizeof(Message) / sizeof(Sample));
#ifndef DSP_CORE_ONLY
    origins.resize(records);
#endif
  }
  unsigned capacity() const { return storage.size() * sizeof(Sample) / sizeof(Message); }
  void clear() { count = dropped = 0; }
  Message get(unsigned index) const {
    Message m;
    if (index < count)
      std::memcpy(&m, reinterpret_cast<const uint8_t *>(storage.data()) + index * 8, 8);
    return m;
  }
  void put(unsigned index, const Message &m) {
    if (index < capacity())
      std::memcpy(reinterpret_cast<uint8_t *>(storage.data()) + index * 8, &m, 8);
  }
  bool append(const Message &m) {
    if (count >= capacity()) {
      ++dropped;
      return false;
    }
    put(count++, m);
    return true;
  }
  uint16_t word(unsigned index) const {
    if (index / 4 >= count)
      return 0;
    auto b = reinterpret_cast<const uint8_t *>(storage.data()) + 2 * index;
    return b[0] | unsigned(b[1]) << 8;
  }
  void write(unsigned index, uint16_t value) {
    if (index / 4 >= count)
      return;
    auto b = reinterpret_cast<uint8_t *>(storage.data()) + 2 * index;
    b[0] = uint8_t(value);
    b[1] = uint8_t(value >> 8);
  }
};
} // namespace dsp
