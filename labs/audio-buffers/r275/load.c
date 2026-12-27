#include <stdint.h>
typedef uint32_t U;
#define B 0x2007f000u
#define W(x) (*(volatile U *)(x))
#define D(x) W(0x50000000 + (x))
#define E(x) W(0xe000e000 + (x))
#define BUS W(0x40068000)
#define INFO ((volatile U *)(B + 3328))
#define RAM ((volatile U *)(B + 3392))
#define T E(0x18)
#define DATA ((volatile U *)(B + 2048))
#define END __asm volatile("dsb\nisb" ::: "memory")
__attribute__((naked, used)) void finish(void) { __asm("bkpt #0"); }
// Stackless peer on a separate word. Count completed bursts.
__attribute__((naked, used)) void peer(void) {
    __asm volatile("ldr r0,=0x2007fd00\nldr r1,[r0]\nmovs r2,#0\n"
                   "1: .rept 8\nldr r3,[r1]\nadds r3,#1\nstr r3,[r1]\n.endr\n"
                   "adds r2,#1\nstr r2,[r0,#4]\nb 1b");
}
void irq(void) {
    D(0x400) = 1;
    U x = INFO[6];
    for (U j = 0; j < 16; j++)
        x += RAM[j];
    INFO[6] = x;
    INFO[4]++;
    END;
}
void start(void) {
    U mask = E(0x100), v = E(0xd08);
    E(0x180) = mask;
    E(0xd08) = B + 3072;
    D(0x404) = 1;
    E(0x100) = 1024;
    END;
    __asm volatile("cpsie i" ::: "memory");
    U dest = INFO[2];
    for (U row = 0; row < 8; row++) {
        U traffic = row >= 2;
        U interrupt = row & 1;
        BUS = row >= 6 ? 0x1100 : row >= 4 ? 1 : 0;
        while (!(W(0x40068004) & 1)) {
        }
        for (U i = 0; i < 32; i++) {
            W(B + 348) = 0;
            W(B + 380) = 0;
            W(B + 384) = 2048;
            W(B + 388) = 1;
            U before = INFO[4];
            U release = T;
            if (traffic) {
                D(64) = B + 3456;
                D(68) = dest;
                D(72) = 4096;
                D(76) = (63u << 17) | (1 << 13) | 9;
            }
            if (interrupt) {
                D(0) = B + 3488;
                D(4) = B + 3504;
                D(8) = 256;
                D(12) = (63u << 17) | 9;
            }
            U t = T;
            U result = ((U(*)(U, U, U))(B + 353))(B + 380, B + 1856, B + 776);
            U delta = (t - T) & 0xffffff;
            if (result != 32)
                INFO[5]++;
            if (INFO[4] - before != interrupt)
                INFO[8 + row]++;
            while (((D(76) | D(12)) & (1 << 26)) || INFO[4] - before != interrupt) {
            }
            U span = (release - T) & 0xffffff;
            if (span > 65535 || delta > span)
                INFO[5]++;
            for (U s = 0; s < 32; s++)
                if (W(B + 520 + 4 * s) != (s < 16 ? 0 : 3000))
                    INFO[5]++;
            DATA[row * 32 + i] = delta | (span << 16);
            D(0x400) = 2;
        }
    }
    __asm volatile("cpsid i" ::: "memory");
    BUS = 0;
    D(0x404) = 0;
    for (U i = 0; i <= 64; i += 64) {
        D(i + 12) = 0;
        D(i) = 0;
        D(i + 4) = 0;
        D(i + 8) = 0;
    }
    E(0x180) = 1024;
    E(0xd08) = v;
    E(0x100) = mask;
    END;
    INFO[7] = INFO[1];
    finish();
}
