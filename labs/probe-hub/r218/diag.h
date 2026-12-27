#ifndef MM_DIAG_H
#define MM_DIAG_H
#include "mm_comm.h"
#if MC_VERSION != 1 || MC_BYTES < 17
#error Requires R209 v1
#endif
#define DIAG_VERSION 1u
#define DIAG_DEPTH 8u
typedef struct {
  uint64_t frame;
  uint32_t word;
} diag_record;
typedef struct {
  mc_cursor cursor;
  diag_record records[DIAG_DEPTH];
  uint32_t overrun, underrun, irq, dropped;
} diag_ring;
typedef struct {
  mc_frame reply;
  mc_session owner;
} diag_sink;
/* Zero initialize. One PB writer. One separate IRQ writer. One RR reader.
   Caller supplies valid distinct pointers. No transport access on PB or IRQ. */
void diag_irq(diag_ring *);
mc_result diag_log(diag_ring *, const fw_clock *, uint32_t word, int overrun,
                   int underrun);
/* One RR step, exclusive use of this link's byte channel. */
mc_result diag_step(diag_ring *, diag_sink *, mc_link *, mc_session);
#endif
