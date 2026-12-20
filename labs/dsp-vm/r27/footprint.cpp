#include "engine.hpp"
// Data sizes are recorded as ELF symbol sizes, no firmware is produced.
using namespace undertow;
extern "C" {
char instance[sizeof(Machine)];
char program_metadata[sizeof(dsp::Program)];
char vm_object[sizeof(dsp::VM)];
char io_windows[6 * dsp::Frames * sizeof(Sample)];
char delay_history[sizeof(Room) + sizeof(Echo)];
char trace_window[sizeof(Row) * MaxPull];
char modulation[sizeof(Taps)];
char route[sizeof(Patch)];
}
