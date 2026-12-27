#ifndef MM_FRAME_CLOCK_H
#define MM_FRAME_CLOCK_H
#include "fw.h"
#if FW_VERSION != 1 || FW_FRAMES != 32
#error "Frame clock requires FW-T05 v1 (32 frames)"
#endif
#define FRAME_CLOCK_VERSION 1u
#ifdef __cplusplus
extern "C" {
#endif

/* Single owner. Treat fields as read-only between calls. Publish the
   returned snapshot by value to all consumers of the same block. */
typedef struct {
  uint64_t epoch; /* opaque identity agreed by caller, zero allowed */
  fw_clock block;
} frame_tick;
typedef struct { frame_tick next; } frame_source;

/* Both functions return 1 on success. Failure leaves all objects intact.
   Start on an absolute block boundary. Re-start is an explicit rebase.
   Provide separate storage for source and output. */
int frame_start(frame_source *source, uint64_t epoch, uint64_t first, uint32_t rate);
int frame_next(frame_source *source, frame_tick *out);

#ifdef __cplusplus
}
#endif
#endif
