#ifndef MM_BIOS216_H
#define MM_BIOS216_H
#include "boot205.h"
#include "control.h"
#include "pixel.h"
#if PX_VERSION != 1 || HC_VERSION != 1
#error expected v1
#endif
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
  b205 *boot;
  hc_port input;
  hc_batch events;
  px_sink oled, rgb;
  uint8_t page[32], led[3];
  unsigned cursor;
} bios_work;
typedef struct {
  bios_work *work;
  unsigned retired, selected;
} bios_owner;
typedef void (*bios_release)(void *, bios_work *);
int bios_begin(bios_owner *, bios_work *, b205 *, uint32_t session,
               const px_view *oled, const px_view *rgb);
const char *bios_input(bios_owner *, const fw_clock *, hc_report);
const char *bios_line(bios_owner *, const char *);
int bios_tick(bios_owner *);
int bios_handoff(bios_owner *, bios_release, void *);
#ifdef __cplusplus
}
#endif
#endif
