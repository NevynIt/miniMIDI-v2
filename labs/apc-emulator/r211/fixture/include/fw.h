#ifndef MM_FW_H
#define MM_FW_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define FW_VERSION 1u
#define FW_FRAMES 32u
typedef struct {
  uint64_t first; /* inclusive audio frame */
  uint32_t rate;
  uint32_t frames;
} fw_clock;
typedef struct {
  uint8_t status, a, b;
} fw_midi;
typedef struct {
  fw_clock clock;
  const fw_midi *events; /* ordered, borrowed until return */
  uint32_t count;
} fw_block;
/* Test observation only. Return a deterministic word, not elapsed time. */
typedef uint32_t (*fw_pb)(void *state, const fw_block *block);
typedef uint32_t (*fw_rr)(void *state, const fw_clock *clock);
typedef uint32_t (*fw_callable)(void *state, uint32_t argument);
typedef struct {
  uint32_t version;
  fw_pb pb;
  fw_rr rr;
  fw_callable call;
} fw_entries;
#ifdef __cplusplus
}
#endif
#endif
