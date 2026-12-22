// One transient input buffer per instance. Only expose copies of verified PCM.
#include "mmb1.hpp"

static uint8_t input[mmb1::sd_limit];
static mmb1::Bank bank;

extern "C" {
uint8_t *buffer() { return input; }
int load(unsigned n) {
    bank = {};
    return int(mmb1::decode(input, n, bank));
}
unsigned frames(unsigned id) {
    const auto *s = bank.find(id);
    return s ? s->frames : 0;
}
int root(unsigned id) {
    const auto *s = bank.find(id);
    return s ? s->root : -1;
}
const uint8_t *pcm(unsigned id) {
    const auto *s = bank.find(id);
    return s ? s->pcm : nullptr;
}
}
