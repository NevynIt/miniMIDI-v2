#pragma once
#include "profile.h"
#include <cstdint>
#include <span>

// USB ↔ DSP contract. All callbacks run exclusively on core 1.
namespace engine {
constexpr unsigned maxEvents = 16;
constexpr int rate = 48000, frames = 64, channels = MM_CHANNELS, ports = MM_MIDI_PORTS;
struct Frame {
    int16_t sample[channels];
};
// One USB-MIDI 1.0 event packet. Port is 1-based. CIN determines the valid bytes.
struct Midi {
    uint8_t port, cin, status, data1, data2;
};
using Input = std::span<const Frame, frames>;
using Output = std::span<Frame, frames>;
using Events = std::span<const Midi>;
bool init();                                     // Once at boot. Return false to block arming.
void reset();                                    // Clear voices and history on arm, quiet or overflow.
bool process(Input in, Output out, Events midi); // False mutes the engine until re-armed.
} // namespace engine
