// Minimal firmware consumer. Initialize once before starting audio. Keep both
// images alive. Zero-initialized banks resolve to the stock voice on failure.
#include "embedded.hpp"
#include "mmb1.hpp"

namespace concert {
static mmb1::Bank flash, sd;

bool start(const uint8_t *image, size_t bytes) {
    if (mmb1::decode(mmb1::embedded, sizeof(mmb1::embedded), flash) != mmb1::Error::ok)
        return false;
    return mmb1::decode(image, bytes, sd) == mmb1::Error::ok;
}

const mmb1::Sample *attack(unsigned id) {
    if (const auto *s = sd.find(id))
        return s;
    return flash.find(id); // nullptr selects the existing synth
}
} // namespace concert
