#ifndef MM_PROJECT273_H
#define MM_PROJECT273_H
#include "action.h"
#include "vfs264.h"
#ifdef __cplusplus
extern "C" {
#endif
#define L08_VERSION 1u
#define L08_BANK 320u
#define L08_REFS 3u
typedef enum { L08_ASSET = 1, L08_TAKE, L08_UNDO } l08_kind;
typedef struct {
  char name[VF_NAME];
  uint32_t kind, length, crc;
} l08_ref;
typedef struct {
  action_state snapshot;
  uint32_t ids[ACTION_CAP], count;
  l08_ref refs[L08_REFS];
} l08_image;
typedef enum {
  L08_IDLE,
  L08_SCAN_A,
  L08_SCAN_B,
  L08_SELECT,
  L08_RECALL,
  L08_CHECK,
  L08_FETCH,
  L08_RESERVE,
  L08_INVALIDATE,
  L08_BARRIER,
  L08_BODY,
  L08_SYNC,
  L08_SEAL,
  L08_COMMIT,
  L08_EMPTY,
  L08_PREPARED,
  L08_SAVED,
  L08_IO,
  L08_CORRUPT,
  L08_UNSUPPORTED,
  L08_MISSING,
  L08_CHANGED
} l08_phase;
typedef struct {
  vf_volume *v;
  uint32_t base, active, generation, index, pos, crc;
  l08_phase phase;
  bool saving, waiting, opened;
  vf_handle handle;
  vf_ticket ticket;
  aq_token token;
  l08_image image;
  unsigned char banks[2][L08_BANK], chunk[256], zero;
} l08_service;
/* Exclusive volume with immutable named dependencies already defined.
   Reserve [base,base+640) for two banks. Begin with all zeros. */
bool l08_begin(l08_service *, vf_volume *, uint32_t base);
bool l08_save(l08_service *, const action_hub *, action_peer, const l08_ref *,
              uint32_t);
bool l08_recall(l08_service *);
l08_phase l08_step(l08_service *);
bool l08_busy(const l08_service *);
uint32_t l08_crc(const unsigned char *, uint32_t);
/* Configuration only. Supply fresh, disjoint hub, arena and epoch. */
bool l08_prepare(const l08_service *, action_hub *, mm_arena *, uint32_t,
                 const action_spec *, uint32_t);
#ifdef __cplusplus
}
#endif
#endif
