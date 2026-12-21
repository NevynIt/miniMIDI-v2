#include "starter.hpp"
// Object symbols only. Never linked into the firmware. Compare with the real
// maps.
extern "C" {
unsigned char vm_bytes[sizeof(dsp::VM)];
unsigned char rack_bytes[sizeof(dsp::Rack)];
unsigned char voice_bytes[sizeof(dsp::Voice)];
unsigned char part_bytes[sizeof(dsp::Part)];
unsigned char sample_bytes[sizeof(dsp::Sample) * dsp::Frames];
unsigned char program_bytes[sizeof(dsp::Program)];
unsigned char instrument_bytes[sizeof(dsp::Instrument)];
unsigned char label_bytes[sizeof(dsp::Label)];
unsigned char held_bytes[sizeof(dsp::Held)];
unsigned char keys_bytes[sizeof(starter::Keys<starter::Shared>)];
unsigned char slot_bytes[sizeof(starter::Voice)];
}
