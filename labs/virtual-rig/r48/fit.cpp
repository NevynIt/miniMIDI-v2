// Compile-only footprint of the shared single-instrument consumer, without
// host replay state, three simulated boards, score, or diagnostic history.
#include "instrument.hpp"
namespace r48 {
Owners owners;
Piano instrument;
static_assert(sizeof(Owners) == 68 && sizeof(Piano) == 128);
Result consume(const Packet &event) { return owners.receive(event, instrument); }
Result bind(unsigned source, Path path) { return owners.route(source, path, instrument); }
Result panic() { return owners.panic(instrument); }
Result resume() { return owners.resume(); }
int16_t render() { return instrument.next(); }
} // namespace r48
