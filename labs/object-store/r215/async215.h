#ifndef MM_ASYNC215_H
#define MM_ASYNC215_H
#include "memory.h"
#ifdef __cplusplus
extern "C" {
#endif
#define AQ_VERSION 1u
#define AQ_DEPTH 4u
#define AQ_BYTES 64u
typedef enum {
  AQ_ACCEPTED,
  AQ_BUSY,
  AQ_ERROR,
  AQ_READY,
  AQ_CANCELLED,
  AQ_FAILED
} aq_status;
typedef struct {
  uint32_t slot, generation;
} aq_token;
typedef struct {
  uint32_t session, op, offset, length;
} aq_request;
typedef struct {
  aq_token token;
  aq_request request;
  unsigned char *data;
} aq_job;
typedef struct {
  uint32_t session, offset, length;
  const unsigned char *data;
} aq_range;
/* Private fields. One submitting owner, one servicing owner. Do not copy. */
typedef struct {
  uint32_t state, cancelled, generation;
  aq_request request;
  mm_cell *cells;
  unsigned char *data;
} aq_slot;
typedef struct {
  aq_slot slots[AQ_DEPTH];
  uint32_t push, pull;
} aq_queue;

/* Quiescent setup. New queue lifetime invalidates all handles. */
bool aq_init(aq_queue *, mm_arena *);
/* Client. Submit optionally copies length bytes into staging for a write. */
aq_status aq_submit(aq_queue *, aq_request, const unsigned char *input,
                    aq_token *);
/* Optional external buffer, exclusively lent through retirement. No copy. */
aq_status aq_submit_span(aq_queue *, aq_request, unsigned char *buffer,
                         uint32_t capacity, aq_token *);
aq_status aq_cancel(aq_queue *, aq_token);
aq_status aq_poll(aq_queue *, aq_token, aq_range *);
aq_status aq_retire(aq_queue *, aq_token);
/* Worker. Exactly one finish per successful take, after last buffer access.
   Report zero or short transfer as failure. */
aq_status aq_take(aq_queue *, aq_job *);
bool aq_cancelled(aq_queue *, aq_token);
aq_status aq_finish(aq_queue *, aq_token, uint32_t transferred);
#ifdef __cplusplus
}
#endif
#endif
