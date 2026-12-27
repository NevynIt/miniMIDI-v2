#ifndef SLICE
#define SLICE 0
#endif
#include <stdint.h>
#include "receiver.h"
#include "catalog.h"
#define W(x) (*(volatile uint32_t *)(x))
#define P(x) W(0x50300000 + (x))
#define D(x) W(0x50000000 + (x))
#ifdef ALPHA
#define B 0x2007f000u
#define IO 0x40028000u
#define PAD 0x40038004u
#define US W(0x400b0028)
#define TX 4
#define RX 5
#define MASK 0x330u
#else
#define B 0x20018000u
#define IO 0x40014000u
#define PAD 0x4001c004u
#define US W(0x40054028)
#define TX 5
#define RX 4
#define MASK 0x330u
#endif
#define R ((volatile uint32_t *)(B + 3456))
#define N 32768u
#define HALF (N / 2)
#define CAP ((volatile int16_t *)(B + 2304))
#define BUF ((volatile uint32_t *)(B + 3328))
#define BANK ((volatile uint8_t *)B)
#define INS P(0xd8)
#define PIN P(0xdc)
static void pins(int on) {
    for (unsigned i = 4; i <= 9; i++)
        if (MASK & (1u << i)) {
            W(IO + 4 + i * 8) = on ? 7 : 31;
#ifdef ALPHA
            W(PAD + 4 * i) = on ? (i == 5 ? 0x52 : 0x12) : 0x116;
#else
            W(PAD + 4 * i) = on ? 0x56 : 0x56;
#endif
        }
}
static void setup(void) {
#ifdef ALPHA
    // R120 lead reduced to 32 bits. 144 MHz / 31.25 / 3.
    const uint16_t code[] = {0x7001, 0x5801, 0xf83e, 0x6001, 0x4801, 0x1843};
    P(0xc8) = 0x1f4000;
    PIN = (2u << 26) | (8 << 5);
    INS = 0xe000;
    INS = 0xe083;
#else
    // Sync on FS then launch on low, sample on high.
    const uint16_t code[] = {0x2089, 0x6001, 0x2088, 0x4001, 0x2008};
#endif
    for (unsigned i = 0; i < sizeof code / 2; i++)
        P(0x48 + 4 * i) = code[i];
    PIN = (1u << 26) | (TX << 5);
    INS = 0xe000;
    INS = 0xe081;
    PIN = (1 << 20) | (RX << 15) | TX
#ifdef ALPHA
          | (2u << 29) | (8 << 10)
#endif
        ;
    P(0xcc) =
#ifdef ALPHA
        5 << 12;
#else
        (4 << 12) | (1 << 7);
#endif
    P(0xd0) = 0x30000;
    P(0) = 0x110;
    INS = 0;
    pins(1);
}
#ifdef ALPHA
static uint32_t word(unsigned k) {
    unsigned n = k % HALF, v = k / HALF, x = 0;
#ifdef FAULT
    if (!v && n < 3072) {
        if (n < 792)
            return k << 16 | (BANK[n] ^ (n == 10));
        if (n >= 1024 && n < 1088)
            return k << 16 | BANK[n - 1024];
        return k << 16;
    }
    if (!v)
        n -= 3072;
#endif
    if (n < 792)
        x = BANK[n] + (n == 356 ? 2 * v : 0);
    if (n == 800)
        x = 0x4501 + v;
    if (n >= 832) {
        unsigned m = (n - 832) % 2048;
        if (m == 0)
            x = 0x903c;
        if (m == 1)
            x = 0x6301;
        if (m == 512)
            x = 0x903c;
        if (m == 513)
            x = 0x4002;
        if (m == 1024)
            x = 0x803c;
        if (m == 1536)
            x = 0x9040;
        if (m == 1537)
            x = 0x5003;
        if (m == 1824)
            x = 0xb07b;
    }
    return k << 16 | x;
}
static void play(void) {
    uint32_t h = 0;
    D(0) = 0x50300020;
    D(4) = B + 3328;
    D(8) = N;
    D(12) = (12 << 17) | (1 << 12) | (7 << 8) | (1 << 6) | 9;
    for (unsigned i = 0; i < 4; i++)
        P(0x10) = word(i);
    unsigned start = US;
    P(0) = 1;
    for (unsigned i = 0; i < N; i++) {
        while (D(8) >= N - i)
            if (US - start > 850000)
                goto end;
        if (i + 4 < N)
            P(0x10) = word(i + 4);
        uint32_t w = BUF[i % 32];
        if (i >= 3) {
            unsigned k = i - 3;
            unsigned tag = k;
#ifndef FAULT
            if (k % HALF >= 832 && k % 32 == 1)
                tag ^= (word(k) & 3) << 14;
#endif
            if ((w >> 16) != tag) {
                if (!R[2]) {
                    R[3] = i;
                    R[4] = w;
                }
                R[2]++;
            }
            unsigned m = k % HALF;
            if (m >= 864 + SLICE && m < 1120 + SLICE)
                CAP[k / HALF * 256 + m - 864 - SLICE] = w;
            h = h * 33 + (uint16_t)w;
            if (m == HALF - 1 || k == N - 4) {
                R[6 + k / HALF] = h;
                h = 0;
            }
        }
        R[1] = i + 1;
    }
end:
    R[5] = US - start;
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
}
#else
typedef struct {
    uint32_t low, high, rate, n, events, count;
    uint8_t midi[3];
} Block;
static void play(void) {
    Receiver r = {0};
    unsigned gate = 0;
    Block b = {0, 0, 48000, 32, 0, 0, {0}};
    b.events = (unsigned)b.midi;
    unsigned start = US;
    for (int i = 0; i < 3; i++)
        P(0x10) = 0;
    P(0) = 1;
    for (unsigned k = 0; k < N; k++) {
        while (P(4) & 256)
            if (US - start > 1500000)
                return;
        unsigned w = P(0x20), n = k % HALF, v = k / HALF;
        if (!k)
            start = US;
        if (w >> 16 != k) {
            R[2]++;
            R[3] = k;
            R[4] = w;
            return;
        }
        unsigned pcm = 0;
        unsigned epoch = v + 1;
#ifdef FAULT
        epoch += 3;
        if (!v && n < 3072) {
            if (n == 0)
                begin(&r, 1, 800, 792, CRC0);
            if (n < 792)
                feed(&r, BANK, n, w);
            if (n == 792 && !seal(&r))
                R[11] |= 1;
            if (n == 1024)
                begin(&r, 2, 1824, 792, CRC0);
            if (n >= 1024 && n < 1088)
                feed(&r, BANK, n - 1024, w);
            if (n == 1824 && r.phase == COPY && r.used == 64) {
                reject(&r);
                R[11] |= 2;
            }
            if (n == 2048 && !begin(&r, 1, 2848, 792, CRC0))
                R[11] |= 4;
            P(0x10) = k << 16;
            continue;
        }
        if (!v)
            n -= 3072;
#endif
        if (!n) {
            gate = 0;
            begin(&r, epoch, k + 800, 792, v ? CRC1 : CRC0);
        }
        if (n < 792)
            feed(&r, BANK, n, w);
        if (n == 792 && !seal(&r))
            return;
        if (n == 800) {
            if ((uint16_t)w != 0x4501 + v || !grant(&r, epoch, k))
                return;
            __asm__ volatile("dsb\nisb" ::: "memory");
            ((void (*)(void *))INIT)((void *)STATE);
            R[6 + v] = US - start;
        }
        if (n >= 832 && r.phase == LIVE) {
            unsigned j = n % 32;
            if (n >= 864 && gate)
                pcm = (uint16_t)((volatile int *)(B + 532))[j];
            if (!j) {
                b.midi[0] = w >> 8;
                b.midi[1] = w;
                b.count = b.midi[0] != 0;
                b.low = k;
            }
            if (j == 1)
                b.midi[2] = w >> 8;
        }
        unsigned tag = k;
#ifndef FAULT
        if (n >= 832 && n % 32 == 1)
            tag ^= (w & 3) << 14;
#endif
        P(0x10) = (tag << 16) | pcm;
        if (n >= 832 && n % 32 == 31 && r.phase == LIVE) {
            unsigned t = US;
            if (b.count)
                gate = b.midi[0] == 144;
            if (b.midi[0] == 176)
                ((void (*)(void *))INIT)((void *)STATE);
            if (((unsigned (*)(void *, Block *, unsigned))PORT)((void *)STATE, &b, TABLE) != 32)
                return;
            unsigned dt = US - t;
            R[9] += dt;
            if (dt > R[10])
                R[10] = dt;
        }
        R[1] = k + 1;
        R[5] = US - start;
    }
}
#endif
__attribute__((naked, used)) void park(void) { __asm__("b ."); }
void start(void) {
#ifdef ALPHA
    unsigned at = US;
    while (US - at < 150000) {
    }
#else
    unsigned old = W(0xe000ed08);
    W(0xe000ed08) = B + 2816;
#endif
    setup();
    play();
    P(0) = 0;
    pins(0);
#ifndef INITIAL
    PIN = (1u << 26) | (TX << 5);
    INS = 0xe080;
#ifdef ALPHA
    PIN = (2u << 26) | (8 << 5);
    INS = 0xe080;
#endif
#endif
    R[8] = P(8);
    P(8) = 0x01010101;
    P(0xd0) = 0x40000000;
    P(0xd0) = 0xc0000;
    P(0xcc) = 0x1f000;
    P(0xc8) = 0x10000;
    PIN = 0x14000000;
    INS = 0;
    for (unsigned i = 0; i < 6; i++)
        P(0x48 + 4 * i) = 0;
    P(0) = 0x110;
#ifndef ALPHA
    W(0xe000ed08) = old;
#endif
    R[0] = 0x1234;
    park();
}
#if defined(FAULT) && !defined(ALPHA)
void *memset(void *dst, int v, unsigned n) {
    volatile unsigned char *p = dst;
    while (n--)
        *p++ = v;
    return dst;
}
#endif
