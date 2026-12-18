// Compile only. Exercise the exact RP2040 ABI with stack-usage accounting.
#include "mixer.hpp"
#include "ferry.hpp"

void audioProbe(const int16_t *const s[5], int16_t *l, int16_t *r, const uint8_t c[7], const uint32_t f[7],
                unsigned m, uint16_t p[9], void (*fx)(unsigned, int16_t *)) {
    studio::mixBlock(s, l, r, c, f, m, p, fx);
}
void clockProbe(studio::Ferry &ferry, unsigned ms, unsigned command) {
    if (command == 0)
        ferry.start();
    if (command == 1)
        ferry.lead();
    if (command == 2)
        ferry.stop();
    if (command == 3)
        ferry.scene(1);
    ferry.tick(ms);
}
