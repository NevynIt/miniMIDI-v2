#ifndef MM_VFS264_H
#define MM_VFS264_H
#include "storage238.h"
#ifdef __cplusplus
extern "C" {
#endif
#define VF_VERSION 1u
#define VF_MAX 8u
#define VF_NAME 36u
typedef enum {
  VF_OK,
  VF_BUSY,
  VF_INVALID,
  VF_MISSING,
  VF_OFFLINE,
  VF_STALE,
  VF_RANGE,
  VF_DENIED,
  VF_ACCEPTED,
  VF_READY,
  VF_FAILED,
  VF_CANCELLED
} vf_status;
typedef struct {
  uint32_t slot, generation, session;
} vf_handle;
typedef struct {
  aq_token token;
  uint32_t session;
} vf_ticket;
typedef struct {
  uint32_t offset, length, revision;
} vf_extent;
/* Internal tables. Do not copy a live volume. */
typedef struct {
  char name[VF_NAME];
  uint32_t base, capacity, length, revision, active;
  bool paired;
} vf_object;
typedef struct {
  uint32_t generation, index, bank, length, revision, written, pending;
  bool live, writer, failed;
} vf_slot;
typedef struct {
  uint32_t generation, owner, op, offset, length;
} vf_job;
typedef struct {
  st_store *hal;
  uint32_t session, count;
  vf_object objects[VF_MAX];
  vf_slot handles[VF_MAX];
  vf_job jobs[AQ_DEPTH];
} vf_volume;
/* Setup over one exclusive mounted R238 instance. paired reserves two
   consecutive capacity-byte banks. active selects the original bank. */
bool vf_init(vf_volume *, st_store *);
bool vf_define(vf_volume *, const char *, uint32_t base, uint32_t capacity,
               uint32_t length, bool paired, unsigned active);
/* target_length zero opens a snapshot. Positive reserves a replacement. */
vf_status vf_open(vf_volume *, const char *, uint32_t target_length,
                  vf_handle *);
vf_status vf_close(vf_volume *, vf_handle);
vf_status vf_stat(vf_volume *, vf_handle, vf_extent *);
vf_status vf_range(vf_volume *, vf_handle, uint32_t offset, uint32_t length,
                   vf_extent *);
vf_status vf_read(vf_volume *, vf_handle, uint32_t offset, unsigned char *,
                  uint32_t capacity, uint32_t length, vf_ticket *);
vf_status vf_write(vf_volume *, vf_handle, uint32_t offset, unsigned char *,
                   uint32_t capacity, uint32_t length, vf_ticket *);
vf_status vf_replace(vf_volume *, vf_handle, vf_ticket *);
vf_status vf_cancel(vf_volume *, vf_ticket);
/* Terminal poll consumes the ticket. Returns object-relative offsets. */
vf_status vf_collect(vf_volume *, vf_ticket, aq_range *);
#ifdef __cplusplus
}
#endif
#endif
