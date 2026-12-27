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
#define DIFF(t) (((t)-T) & 0xffffffu)
#define PERIOD 96000u
void irq(void) {
  U t = T;
  D(0x400) = 1;
  U x = INFO[6];
  for (U j = 0; j < 16; j++)
    x += RAM[j];
  INFO[6] = x;
  INFO[4]++;
  INFO[8] = DIFF(t);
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
  U dest = INFO[2], stress = INFO[3], origin = T;
  for (U i = 0; i < 32; i++) {
    volatile U *r = DATA + 8 * i;
    U due = i * PERIOD;
    while (DIFF(origin) < due) {
    }
    r[0] = DIFF(origin) - due;
    U before = INFO[4];
    INFO[8] = 0;
    if (stress) {
      D(64) = B + 3456;
      D(68) = dest;
      D(72) = 4096;
      D(76) = (63u << 17) | (1 << 13) | 9;
      D(0) = B + 3488;
      D(4) = B + 3504;
      D(8) = 256;
      D(12) = (63u << 17) | 9;
    }
    U t = T;
    W(B + 1856) = 32 * i;
    if (i < 4) {
      W(B + 1876) = 1 - (i & 1);
      W(B + 1880) = i == 2 ? 0x905a3c80 : 0x905a3c90;
    } else {
      W(B + 1876) = 4;
      W(B + 1880) = 0x90633c90;
      W(B + 348) = 0;
      W(B + 380) = 0;
      W(B + 384) = 2048;
      W(B + 388) = 1;
    }
    U result = ((U(*)(U, U, U))(B + 353))(B + 380, B + 1856, B + 776);
    U hash = 2166136261u;
    for (U j = 0; j < 32; j++) {
      int n = (i * 32 + j) % 160;
      int sample = ((n < 80 ? n : 160 - n) - 40) * 40;
      U pulse = W(B + 520 + 4 * j);
      int layer = sample + (int)pulse / 2;
      W(B + 660 + 4 * j) = layer;
      hash = (hash ^ (U)layer) * 16777619u;
    }
    if (i == 16)
      while (DIFF(t) < 60000) {
      }
    U pb = DIFF(t);
    r[1] = pb;
    r[5] = hash;
    U fault = pb > 57600;
    r[7] = fault;
    if (!fault) {
      t = T;
      U peak = 0;
      for (U j = 0; j < 32; j++) {
        int x = W(B + 660 + 4 * j);
        U a = x < 0 ? -x : x;
        if (a > peak)
          peak = a;
      }
      r[6] = peak;
      r[2] = DIFF(t);
    } else {
      r[6] = 0;
      r[2] = 0;
    }
    while (((D(76) | D(12)) & (1 << 26)) || INFO[4] - before != stress) {
    }
    D(0x400) = 2;
    r[4] = INFO[8];
    r[3] = DIFF(origin) - due;
    if (result != 32 || r[3] >= PERIOD)
      INFO[5]++;
  }
  __asm volatile("cpsid i" ::: "memory");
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
