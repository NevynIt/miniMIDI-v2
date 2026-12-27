#ifndef MM_REGISTRY_H
#define MM_REGISTRY_H
#include "mm_comm.h"
#if MC_VERSION != 1
#error Requires R209 v1
#endif
#ifdef __cplusplus
extern "C" {
#endif
enum {
  MR_SLOTS = 8,
  MR_PORTS = 4,
  MR_GROUP = MR_PORTS + 1,
  MR_COUNT = MR_GROUP * MR_SLOTS
};
enum { MR_COMPUTE = 1, MR_MIDI = 2, MR_CDC = 4, MR_AUDIO = 8, MR_STORAGE = 16 };
typedef enum { MR_OK, MR_INVALID, MR_STALE, MR_BUSY, MR_EXHAUSTED } mr_result;
typedef struct {
  uint32_t uid;
  uint16_t vid, pid;
  uint32_t caps;
} mr_device;
typedef struct {
  mc_session key;
  mr_device device;
} mr_node;
typedef struct {
  uint32_t serial;
  mr_node nodes[MR_COUNT];
} mr_tree;
typedef struct {
  uint32_t attached, count;
  mr_node event[MR_GROUP];
} mr_changes;
/* Single owner. Zero-init tree. Inputs/outputs must not alias tree.
   Board parent {0,0}, child parent current board key. */
uint32_t mr_id(unsigned slot, unsigned port);
const mr_node *mr_get(const mr_tree *, mc_session);
uint64_t mr_match(const mr_tree *, uint32_t required);
mr_result mr_add(mr_tree *, unsigned slot, unsigned port, mc_session parent,
                 mr_device, mr_changes *);
mr_result mr_remove(mr_tree *, mc_session, mr_changes *);
#ifdef __cplusplus
}
#endif
#endif
