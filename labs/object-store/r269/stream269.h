#ifndef MM_STREAM269_H
#define MM_STREAM269_H
#include "storage238.h"
#ifdef __cplusplus
extern "C" {
#endif
#define P24_VERSION 1u
#define P24_BATCH 16u
#define P24_MAX 256u
/* One block is 32 mono S16LE frames. All counts below are blocks, except base
   (bytes), start (absolute audio frames), and the HAL's byte ranges. */
typedef enum {
  P24_PRIME,
  P24_READY,
  P24_ARMED,
  P24_LIVE,
  P24_DRAIN,
  P24_DONE,
  P24_ABORT,
  P24_ERROR
} p24_state;
typedef struct {
  st_store *hal;
  unsigned char *ram;
  uint64_t start;
  uint32_t base, total, capacity, low, high, head, used, position, next, misses,
      session;
  aq_token token;
  uint32_t pending;
  p24_state state;
  bool writer, loop, flush, refill;
} p24;
bool p24_open(p24 *, st_store *, unsigned char *, uint32_t bytes, uint32_t base,
              uint32_t blocks, uint32_t low, uint32_t high, bool writer,
              bool loop);
bool p24_arm(p24 *, uint64_t frame);
bool p24_seek(p24 *, uint32_t block);
void p24_stop(p24 *);
void p24_service(p24 *);
/* Input to recorder or output from reader. Call once per consecutive tick. */
bool p24_block(p24 *, uint64_t frame, unsigned char data[64]);
#ifdef __cplusplus
}
#endif
#endif
