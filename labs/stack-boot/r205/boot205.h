#ifndef MM_BOOT205_H
#define MM_BOOT205_H
#include "fw.h"
#if FW_VERSION != 1 || FW_FRAMES != 32
#error Requires R204 v1
#endif
#ifdef __cplusplus
extern "C" {
#endif
enum { B205_PICO = 1, B205_PICO2 = 2, B205_LINE = 48 };
typedef enum {
  B205_RESET,
  B205_COMMISSION,
  B205_INVALID,
  B205_READY,
  B205_RECOVERY
} b205_state;
typedef struct {
  uint32_t magic, version, board, frames, plan, driver;
} b205_profile;
typedef struct {
  void *ctx;
  void (*quiet)(void *);
  int (*serial)(void *);
  const b205_profile *(*resident)(void *);
  void (*rom)(void *);
} b205_hal;
typedef struct {
  b205_hal hal;
  uint32_t board, plan, driver, serial_up;
  b205_state state;
  unsigned used, bad;
  char buf[B205_LINE];
} b205;
const char *b205_boot(b205 *, b205_hal, uint32_t board, int forced);
const char *b205_byte(b205 *, uint8_t);
const char *b205_status(const b205 *);
#ifdef __cplusplus
}
#endif
#endif
