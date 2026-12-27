#ifndef MM_LIBRARY272_H
#define MM_LIBRARY272_H
#include "action.h"
#include "catalog.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { PAGE272 = 3, QUERY272 = 12, APPLIED272 = 272 };
typedef enum {
  OK272,
  INVALID272,
  MISSING272,
  WAIT272,
  STALE272,
  CHANGED272,
  UNSUPPORTED272,
  REFUSED272
} status272;
typedef struct {
  catalog263 catalog;
  action_hub hub;
  action_peer peer;
  action_state applied;
  uint32_t sequence;
  uint8_t rows[CAP263], count, page;
} library272;
// One serialized owner, one private action hub. Keep arena storage alive.
bool init272(library272 *, mm_arena *, const item263 *, unsigned count,
             uint32_t generation);
status272 search272(library272 *, const char *, unsigned length);
status272 page272(library272 *, unsigned page);
const item263 *row272(const library272 *, unsigned row);
status272 choose272(library272 *, uint32_t id);
status272 supply272(library272 *, ticket263, unsigned part, const digest263 *,
                    uint32_t handle);
status272 cancel272(library272 *, ticket263);
status272 audition272(const library272 *, ticket263, binding263 *out);
status272 apply272(library272 *, ticket263, uint32_t expected_revision);
#ifdef __cplusplus
}
#endif
#endif
