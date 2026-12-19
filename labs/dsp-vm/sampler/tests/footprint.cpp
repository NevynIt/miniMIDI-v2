// Cross-compile the actual audio entry point and report the ARM object sizes.
#include "instrument.hpp"
samples::Instrument instrument;
extern "C" bool render() {
    instrument.tick();
    return instrument.request();
}
