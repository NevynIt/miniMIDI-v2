// SRAM only. Probe Hub host/agent.c ROM lookup and SSI select sequence.
// Run with both cores halted after a successful flash-UID job.
#include <stdint.h>
#define REG(x) (*(volatile uint32_t *)(x))
static inline uint16_t rom(uint32_t a) {
  uint32_t v;
  __asm volatile("ldrh %0,[%1]" : "=r"(v) : "r"(a));
  return v;
}
typedef void (*action)(void);
typedef action (*lookup)(uint16_t *, uint32_t);
__attribute__((section(".entry"))) void entry(void) {
  lookup find = (lookup)(uintptr_t)rom(0x18);
  uint16_t *table = (uint16_t *)(uintptr_t)rom(0x14);
  find(table, 'I' | 'F' << 8)();
  find(table, 'E' | 'X' << 8)();
  uint32_t ss = REG(0x4001800c) & ~0x300u;
  REG(0x4001800c) = ss | 0x200;
  for (int i = 0; i < 4; i++) {
    REG(0x18000060) = i ? 0 : 0x9f;
    while (!(REG(0x18000028) & 8)) {
    }
    ((volatile uint8_t *)0x20000f00)[i] = REG(0x18000060);
  }
  REG(0x4001800c) = ss | 0x300;
  find(table, 'F' | 'C' << 8)();
  find(table, 'C' | 'X' << 8)();
  __asm volatile("bkpt #0");
  for (;;) {
  }
}
