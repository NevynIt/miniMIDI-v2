#ifndef MM_MAPPING260_H
#define MM_MAPPING260_H
#include "action.h"
#include "control.h"
#include "values.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { MAP260_VERSION = 1, MACRO260_CAP = 4 };
typedef struct {
  uint32_t schema;
  uint16_t device;
  uint8_t id, slot, type, unit;
  int16_t lo, hi;
} binding260;
typedef struct {
  binding260 saved;
  uint32_t session;
  int16_t previous, actual;
  bool picked;
} mapping260;
typedef enum { INVALID260, LEARNED260, WAIT260, FOLLOW260, APPLIED260, ORDER260 } map_status260;
// Arm externally. Learn captures the source without moving the destination.
map_status260 learn260(mapping260 *, const hc_event *, const bank224 *, binding260 target);
map_status260 recall260(mapping260 *, binding260, const bank224 *, uint32_t session);
map_status260 move260(mapping260 *, const hc_event *, bank224 *, uint32_t order, uint32_t writer);

typedef struct {
  uint32_t id, value;
} item260;
typedef struct {
  item260 items[MACRO260_CAP];
  action_peer peer;
  uint32_t sequence, revision;
  uint8_t count, index;
  bool pending;
} macro260;
// Zero initialize. One exclusive client per macro, keep sequence between runs.
bool start260(macro260 *, const action_hub *, action_peer, const item260 *, unsigned);
action_status submit260(macro260 *, action_hub *);
// Route an actual action_step result here. Other clients' replies are ignored.
bool feedback260(macro260 *, const action_result *);
#ifdef __cplusplus
}
#endif
#endif
