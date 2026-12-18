#pragma once
#include "engine.hpp"
namespace band {
// Load the insert with the audio rack on the larger startup stack. After
// publication, only the USB core touches the MIDI VM and the routing graph.
bool init();
void input(engine::Midi);
void advance(unsigned milliseconds = 1);
void stop();
bool scoreEdit(const char*, char*, unsigned);
bool command(const char*, bool& ok);
void status(uint32_t* seq, uint32_t* routes);
void output(unsigned destination, engine::Midi);
void release();
} // namespace band

namespace dsp {
class VM;
}
namespace band {
uint32_t audioMap();
void audioRoute(unsigned source, unsigned mask);
uint32_t image(unsigned slot);
bool load(const uint8_t* bytes, unsigned size, unsigned slot);
void replaceChord(dsp::VM*);
} // namespace band
namespace duet {
// Keep the 1 ms audio transfers serviced during long edits and event bursts.
struct UsbWindow {
    bool owner;
    UsbWindow();
    ~UsbWindow();
    UsbWindow(const UsbWindow&) = delete;
};
void workspace(void*);
bool upload(unsigned slot, const uint8_t* bytes, unsigned size);
} // namespace duet
