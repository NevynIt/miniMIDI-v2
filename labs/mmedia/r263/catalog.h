#ifndef MM_CATALOG263_H
#define MM_CATALOG263_H
#include "fw.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { CAP263 = 32, PARTS263 = 4, MMI263 = 1, MODULE263 = 2, PCM263 = 3 };
typedef enum {
  OK263,
  INVALID263,
  MISSING263,
  STALE263,
  WAIT263,
  CHANGED263,
  FULL263,
  EXHAUSTED263
} result263;
typedef struct {
  uint8_t hash[32];
} digest263;
typedef struct {
  uint32_t id, module;
  uint16_t bank;
  uint8_t program, format, parts;
  char name[32];
  digest263 digest[PARTS263];
} item263;
typedef struct {
  uint32_t generation, serial, id;
} ticket263;
typedef struct {
  ticket263 ticket;
  uint32_t module, format, handles[PARTS263];
} binding263;
// Zero initialize. Single serialized owner. Never copy a live owner.
typedef struct {
  const item263 *items, *candidate;
  uint32_t count, generation, serial;
  binding263 active, pending;
} catalog263;
typedef struct {
  catalog263 *owner;
  uint32_t expected_generation;
} call263;
uint32_t select263(void *, uint32_t);
result263 mount263(catalog263 *, const item263 *, uint32_t count,
                   uint32_t generation);
const item263 *find263(const catalog263 *, uint32_t id);
result263 request263(catalog263 *, uint32_t generation, uint32_t id);
result263 program263(catalog263 *, uint32_t generation, unsigned bank,
                     unsigned program);
result263 supply263(catalog263 *, ticket263, unsigned part, const digest263 *,
                    uint32_t handle);
result263 ready263(const catalog263 *, ticket263);
result263 commit263(catalog263 *, ticket263);
result263 cancel263(catalog263 *, ticket263);
result263 stop263(catalog263 *, ticket263);
#ifdef __cplusplus
}
#endif
#endif
