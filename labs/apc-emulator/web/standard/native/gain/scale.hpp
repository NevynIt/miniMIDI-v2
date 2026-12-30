#ifndef MINIMIDI_GAIN_SCALE_HPP
#define MINIMIDI_GAIN_SCALE_HPP
#include "module.hpp"

namespace gain {
// Control 7 uses integer percent. Apply the conversion from MIDI in the caller.
int set_control(int& percent, int code, int value);
int scale(mm::AudioWindow input, mm::AudioWindow output, int percent);
}
#endif
