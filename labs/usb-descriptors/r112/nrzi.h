#pragma once
// Four data bits at once. The state carries J/K and a run of 0..5 ones.
// A nibble emits 4 or 5 symbols, including the stuffed zero after six ones.
#include <stdint.h>
typedef struct {
    uint16_t bits;
    uint8_t count, next;
} Piece;
static Piece nrzi[12][16];
static void init_nrzi(void) {
    for (unsigned state = 0; state < 12; ++state)
        for (unsigned n = 0; n < 16; ++n) {
            unsigned level = state / 6, ones = state % 6, bits = 0, len = 0;
            for (unsigned b = 0; b < 4; b++) {
                if (n & (1u << b))
                    ++ones;
                else {
                    level ^= 1;
                    ones = 0;
                }
                bits = (bits << 2) | (level ? 3 : 1);
                len += 2;
                if (ones == 6) {
                    level ^= 1;
                    ones = 0;
                    bits = (bits << 2) | (level ? 3 : 1);
                    len += 2;
                }
            }
            nrzi[state][n] = (Piece){bits, len, level * 6 + ones};
        }
}
static unsigned encode_audio(const uint8_t* in, unsigned size, uint8_t* buf) {
    unsigned level = 0, acc = 0, count = 0, written = 0;
    for (unsigned i = 0; i < size; i++) {
        unsigned v = in[i];
        for (unsigned shift = 0; shift < 8; shift += 4) {
            Piece p = nrzi[level][(v >> shift) & 15];
            level = p.next;
            acc = (acc << p.count) | p.bits;
            count += p.count;
            buf[written++] = acc >> (count -= 8);
            if (count >= 8)
                buf[written++] = acc >> (count -= 8);
        }
    }
    // SE0, COMP, then at least one K through the next whole byte.
    acc = (acc << 4) | 2;
    count += 4;
    do {
        acc = (acc << 2) | 1;
        count += 2;
    } while (count % 8);
    while (count)
        buf[written++] = acc >> (count -= 8);
    return written;
}
