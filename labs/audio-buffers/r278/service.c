#define T W(0xe000e018)
#define TRACE ((volatile uint32_t *)B)
#define DELAY (32 * LEAD)
_Static_assert(LEAD == 1 || LEAD == 2, "lead");
static unsigned word(unsigned i) { return ((i + 1) << 16) | ((i * 73 + 0xa55au) & 65535u); }
static void play(void) {
    unsigned acc = 0;
#ifdef ALPHA
    D(0) = 0x50300020;
    D(4) = B + 3328;
    D(8) = N;
    D(12) = (12 << 17) | (1 << 12) | (7 << 8) | (1 << 6) | 9;
    for (unsigned i = 0; i < 4; i++)
        P(0x10) = word(i);
#else
    for (int i = 0; i < 3; i++)
        P(0x10) = 0;
    volatile uint32_t *ring = (volatile uint32_t *)(B + 512);
#endif
    unsigned start = US;
    P(0) = 1;
    for (unsigned i = 0; i < N; i++) {
#ifdef ALPHA
        while (D(8) >= N - i)
            if (US - start > 850000)
                goto end;
        unsigned t = T;
        if (i + 4 < N)
            P(0x10) = word(i + 4);
        unsigned w = BUF[i % 32], expect = i < DELAY ? 0 : word(i - DELAY);
        if (i < 256)
            ((volatile uint32_t *)CAP)[i] = w;
#else
        while (P(4) & 256)
            if (US - start > 1500000)
                goto end;
        unsigned t = T;
        if (!i)
            start = US;
        unsigned w = P(0x20), expect = word(i);
        ring[i % 64] = w;
        P(0x10) = i + 3 < DELAY ? 0 : ring[(i + 3 - DELAY) % 64];
#endif
        if (w != expect) {
            if (!R[2]) {
                R[3] = i;
                R[4] = w;
            }
            R[2]++;
        }
        R[1] = i + 1;
        unsigned dt = (t - T) & 0xffffff;
        if (dt > R[6])
            R[6] = dt;
        acc += dt;
        if (i % 32 == 31) {
            if (acc > R[7])
                R[7] = acc;
            if (i < 4096)
                TRACE[i / 32] = acc;
            R[9] += acc;
            acc = 0;
        }
    }
end:
    R[5] = US - start;
    R[10] = LEAD;
#ifdef ALPHA
    R[11] = D(0x400) & 1;
    if (D(8)) {
        D(0x464) = 1;
        while (D(0x464) & 1) {
        }
    }
    D(12) = 0;
    D(0) = 0;
    D(4) = 0;
    D(8) = 0;
    D(0x400) = 1;
#endif
}
