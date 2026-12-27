#ifndef STORAGE238_H
#define STORAGE238_H
#include "async215.h"
#ifdef __cplusplus
extern "C" {
#endif
#define ST_VERSION 1u
#define ST_LIMIT 2048u
#define ST_SLICE 64u
typedef enum { ST_SRAM, ST_PSRAM, ST_FLASH, ST_FILE } st_kind;
typedef enum {
  ST_READ,
  ST_WRITE,
  ST_COPY,
  ST_STREAM_IN,
  ST_STREAM_OUT,
  ST_FLUSH
} st_op;
typedef enum {
  ST_IDLE,
  ST_TAKE,
  ST_STALL,
  ST_STAGE,
  ST_POST,
  ST_PENDING,
  ST_PUBLISH,
  ST_FAIL
} st_action;
typedef struct {
  uint32_t session, next;
  bool writing;
} st_stream;
typedef struct {
  unsigned char *ptr;
  uint32_t length, op;
} st_loan;
typedef struct {
  aq_queue queue;
  aq_job job;
  st_loan loans[AQ_DEPTH];
  unsigned char *base;
  uint32_t size, session, delay, left, moved, mail, actual;
  st_kind kind;
  bool online, active, writable, fail_next, write_error;
} st_store;
/* One scheduler owner. File worker only touches posted job, actual and mail.
   Setup once, then mount only when all tokens have retired. */
bool st_init(st_store *, mm_arena *);
bool st_mount(st_store *, st_kind, unsigned char *base, uint32_t size,
              bool writable);
void st_remove(st_store *);
aq_status st_submit(st_store *, st_op, uint32_t offset, unsigned char *span,
                    uint32_t capacity, uint32_t length, aq_token *);
aq_status st_next(st_store *, st_stream *, unsigned char *, uint32_t capacity,
                  uint32_t length, aq_token *);
aq_status st_flush(st_store *, aq_token *);
st_action st_step(st_store *);
aq_status st_poll(st_store *, aq_token, aq_range *);
aq_status st_cancel(st_store *, aq_token);
aq_status st_retire(st_store *, aq_token);
/* Separate non-RT worker. Service one post with exact count or return failure.
   For FLUSH return 1 for success. Never retain the pointer. */
typedef uint32_t (*st_io)(void *, st_op, uint32_t, unsigned char *, uint32_t);
bool st_worker(st_store *, st_io, void *);
#ifdef __cplusplus
}
#endif
#endif
