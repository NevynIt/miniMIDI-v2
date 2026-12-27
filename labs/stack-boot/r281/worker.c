#include "catalog.h"
#include "receiver.h"
#define WORD(a) (*(volatile uint32_t *)(a))
#define BANK ((volatile uint8_t *)0x20018000)
#define TIME WORD(0x40054028)
typedef struct {
  uint32_t low, high, rate, n, events, count;
  uint8_t midi[3];
} Block;
__attribute__((naked, used)) void finish(void) { __asm__("bkpt #0"); }
__attribute__((used)) void start(unsigned uart, unsigned variant,
                                 unsigned epoch) {
  Receiver *r = (Receiver *)0x20018c00;
  uint32_t frame = epoch * 32;
  WORD(0x20018c20) = 0;
  if (variant > 1 || !begin(r, epoch, frame, 792, variant ? CRC1 : CRC0))
    goto fail;
  uint32_t t = TIME;
  for (unsigned i = 0; i < 792; i++) {
    uint32_t v;
    if (uart) {
      while (WORD(0x40034018) & 16)
        if (TIME - t > 250000)
          goto fail;
      v = WORD(0x40034000);
      if (v > 255)
        goto fail;
    } else
      v = BANK[i];
    if (!feed(r, BANK, i, v))
      goto fail;
  }
  if (!seal(r) || !grant(r, epoch, frame))
    goto fail;
  __asm__ volatile("dsb\nisb" ::: "memory");
  Block b = {frame, 0, 48000, 32, 0, 1, {144, 60, 99}};
  b.events = (uint32_t)b.midi;
  ((void (*)(void *))INIT)((void *)STATE);
  if (((unsigned (*)(void *, Block *, unsigned))PORT)((void *)STATE, &b,
                                                      TABLE) != 32)
    goto fail;
  WORD(0x20018c20) = epoch;
  finish();
fail:
  reject(r);
  finish();
}
