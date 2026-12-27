#include "control.h"
/* Fixture adapters. No HID parser, GPIO access or downstream mapping. */
static hc_port port;
static hc_bank bank;
static hc_encoder dial;
static hc_batch batch;
static uint32_t now;
static const hc_cal profile = {7, 100, 4100, -5000000, 5000000};
static fw_clock clock_at(uint32_t t) { return (fw_clock){t & ~31u, 48000, 32}; }
static hc_result sample(unsigned mask, uint32_t t) {
  fw_clock c = clock_at(t);
  return hc_buttons(&port, &bank, &c, 1, t % 32, mask, &batch);
}
unsigned size(void) { return batch.count; }
unsigned field(unsigned i, unsigned col) {
  if (i >= batch.count)
    return 0;
  const hc_event *e = batch.events + i;
  switch (col) {
  case 0:
    return (uint32_t)e->frame;
  case 1:
    return e->device;
  case 2:
    return e->session;
  case 3:
    return e->kind;
  case 4:
    return e->id;
  case 5:
    return e->action;
  case 6:
    return e->unit;
  case 7:
    return (uint32_t)e->value;
  case 8:
    return (uint32_t)e->y;
  case 9:
    return (uint32_t)e->raw;
  case 10:
    return e->calibration;
  case 11:
    return e->clipped;
  case 12:
    return e->synthetic;
  default:
    return 0;
  }
}
unsigned begin(void) {
  port = (hc_port){0};
  bank = (hc_bank){0};
  dial = (hc_encoder){0};
  batch.count = now = 0;
  return hc_attach(&port, 42, 1, 48000);
}
unsigned length(unsigned id) {
  static const unsigned n[] = {16, 12, 6, 9};
  return id < 4 ? n[id] : 0;
}
unsigned step(unsigned id, unsigned i, unsigned adc) {
  /* R186 test.py key masks with a stable sampling interval. */
  static const uint8_t keys[] = {0, 1,   0, 128, 0, 16, 0, 16,
                                 0, 128, 0, 2,   0, 4,  0, 0};
  static const uint8_t gray[] = {0, 1, 3, 2, 0, 2, 3, 1, 0};
  batch.count = 0;
  if (i >= length(id) || adc > 4500)
    return HC_INVALID;
  if (id == 0 && i < 15) {
    now = i * 960;
    hc_result rc = sample(keys[i], now);
    return rc ? rc : sample(keys[i], now + 480);
  }
  now = id == 0 ? 14400 : id == 3 ? 31 + i / 4 : i * 8;
  fw_clock c = clock_at(now);
  hc_report r = {1, now % 32, HC_DEVICE, 0, 0, 0, 0};
  const hc_cal *cal = 0;
  if (id == 1) {
    if (i < 9) {
      r.kind = HC_ENCODER;
      r.x = gray[i];
      return hc_quadrature(&port, &dial, &c, r, &batch);
    }
    r.kind = i == 11 ? HC_AXIS : HC_REL;
    r.x = i == 9 ? -12 : i == 10 ? 7 : 16384;
    if (i == 11)
      return hc_axis(&port, &c, r, -32768, 32767, &batch);
  } else if (id == 2) {
    if (i == 1 || i == 4) {
      r.kind = HC_GATE;
      r.x = i == 1;
    } else {
      r.kind = HC_CV;
      r.x = i == 0 ? 100 : i == 3 ? 4100 : (int32_t)adc;
      if (i != 5)
        cal = &profile;
    }
  } else if (id == 3) {
    static const uint8_t kinds[] = {HC_BUTTON, HC_CONTACT, HC_CONTACT,
                                    HC_GATE,   HC_CONTACT, HC_DEVICE,
                                    HC_BUTTON, 0,          HC_BUTTON};
    if (i == 7)
      return hc_attach(&port, 42, 2, 48000);
    r.kind = kinds[i];
    r.id = i == 2 ? 1 : 0;
    r.x = r.kind == HC_CONTACT ? 10000 + (int)i * 2000 : 1;
    r.y = r.kind == HC_CONTACT ? 35000 : 0;
    r.touching = r.kind == HC_CONTACT;
    if (i == 8)
      r.x = 0; /* delayed release from retired session */
  }
  return hc_input(&port, &c, r, cal, &batch);
}
#ifdef __wasm__
void *memset(void *dst, int ch, __SIZE_TYPE__ n) {
  for (unsigned i = 0; i < n; ++i)
    ((unsigned char *)dst)[i] = (unsigned char)ch;
  return dst;
}
#else
#include <stdio.h>
int main(void) {
  puts("fixture,step,result,frame,device,session,kind,id,action,unit,x,y,raw,"
       "calibration,clipped,synthetic");
  for (unsigned id = 0; id < 4; id++) {
    if (begin())
      return 1;
    for (unsigned i = 0; i < length(id); i++) {
      unsigned rc = step(id, i, 2100);
      for (unsigned j = 0; j < (size() ? size() : 1); j++) {
        printf("%u,%u,%u", id, i, rc);
        for (unsigned k = 0; k < 13; k++)
          printf(",%d", (int32_t)field(j, k));
        puts("");
      }
    }
  }
}
#endif
