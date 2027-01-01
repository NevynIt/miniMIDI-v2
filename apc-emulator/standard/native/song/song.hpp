// Four notes · common interfaces of the four separately compiled units.
#ifndef MINIMIDI_FOUR_NOTES_HPP
#define MINIMIDI_FOUR_NOTES_HPP
#include "module.hpp"

namespace song {
using mm::i32;
using mm::u32;
using mm::u8;
static_assert(mm::rate == 48000 && mm::frames == 32);

enum Error {
  MissingSong = -10, InvalidSong = -11, MissingSample = -12,
  InvalidSample = -13, InvalidControl = -14, NotReady = -15
};

// State belongs to the instance. The immutable score and PCM follow the controls.
// Each event is a frame offset and a packed MIDI message (status, data1, data2).
constexpr i32 maxEvents = 24;
enum Word {
  Ready, Playing, Position, NextEvent, Key, Velocity, Volume, Trim, Phase, Step,
  Length, EventCount, SampleCount, Events, Pcm = Events + maxEvents * 2
};
constexpr u32 maxSamples = mm::stateWords - Pcm;
constexpr i32 lowestKey = 48, highestKey = 72;
struct Event { i32 offset, message; };
struct Batch { i32 count; Event events[maxEvents]; };

int prepare(i32* state, mm::FileView score, mm::FileView sample);
void sequence(i32* state, Batch& batch);
void render(i32* state, const Batch& batch, mm::AudioWindow output);
}
#endif
