#pragma once
#include "speaker.hpp"

// Reference seam for APC Live at 7abeff1. The panel still owns transport.
// Only global Panic invokes lost() here. Controller detach is independent.
namespace r97 {
template <class Port, class Panel> void poll(Speaker<Port> &sink, Panel &panel) {
    if (sink.service()) {
        panel.stop();
        panel.lost();
        panel.m.panic = true;
        panel.say("Panic · Play to resume");
    }
}

template <class Port, class Panel>
bool dispatch(Speaker<Port> &sink, Panel &panel, Ticket ticket, unsigned source, unsigned status,
              unsigned note, unsigned velocity) {
    const bool play = ticket.play && source == 1 && (status & 0xf0) == 0x90 &&
                      note == 91 && velocity && velocity <= 127;
    if (!sink.accepts(ticket) || (panel.m.panic && !play))
        return false;
    if (play && !sink.armed() && !sink.arm(ticket))
        return false;
    panel.event(source, status, note, velocity);
    if (panel.m.panic && sink.armed())
        sink.panic(); // also cover a Panic raised inside the panel
    return true;
}

// Linear pre-trim preserves the dynamics at quiet settings. The hard bound
// in fold48 is independent. A zero trim always produces intentional silence.
inline Fold monitor48(const int16_t *stereo, int16_t *mono, uint16_t trimQ15, int ceiling) {
    int16_t trimmed[Frames * 2];
    if (trimQ15 > 32768)
        trimQ15 = 0;
    for (unsigned i = 0; i < Frames * 2; ++i)
        trimmed[i] = int16_t(int32_t(stereo[i]) * trimQ15 / 32768);
    return fold48(trimmed, mono, ceiling);
}
} // namespace r97
