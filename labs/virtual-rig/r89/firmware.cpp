// Link-only integration harness. Both targets use the same engine, not a
// separate firmware per surface. No USB, DAC, GPIO, microphone or console.
#include "rig.hpp"
using namespace views;
#include <new>
alignas(Rack) static unsigned char storage[sizeof(Rack)];
static Report report;
volatile uint32_t observed;
int main() {
    auto &rack = *new (storage) Rack{};
    if (!rack.init()) return 1;
    for (unsigned f = 0; f < 192000; f += 32) {
        if (f == 69632 && rack.change(Join, 0, 0, report.revision) != Error::ok) return 2;
        if (f == 70304 && rack.change(Cut, 6, 23, report.revision) != Error::ok) return 3;
        if (f == 76800 && rack.change(Connect, 3, 19, report.revision) != Error::ok) return 4;
        if (f == 80000 && rack.change(Fill, 20, 22, report.revision) != Error::ok) return 5;
        if (f == 182400) rack.wantKey = false;
        if (rack.advance(32) != Error::ok) return 6;
        rack.report(report);
        observed = report.frameLo + report.delivered + rack.pairMask(5, 22) +
                   uint32_t(rack.engine.block(rack.sinks[0]).pcm[0]);
    }
    rack.silence(true);
    return 0;
}
