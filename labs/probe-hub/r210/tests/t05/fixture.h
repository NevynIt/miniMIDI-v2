#ifndef MM_FIXTURE_H
#define MM_FIXTURE_H
#include "fw.h"
#ifdef __cplusplus
extern "C" {
#endif
#define FW_FIXTURE_VERSION 1u
#define FW_BLOCK_CAP 4u
#define FW_EVENT_CAP 4u
typedef struct {
  uint64_t frame;
  fw_midi bytes;
} fw_stimulus;
typedef struct {
  uint32_t version, rate;
  uint64_t first;
  uint32_t blocks, count;
  fw_stimulus input[FW_BLOCK_CAP * FW_EVENT_CAP];
} fw_fixture;
enum fw_result {
  FW_OK = 0,
  FW_BAD_VERSION = 1,
  FW_RANGE = 2,
  FW_ORDER = 3,
  FW_FULL = 4,
  FW_DATA = 5
};
typedef struct {
  fw_clock clock;
  uint32_t count, pb, call, rr;
  uint32_t events[FW_EVENT_CAP]; /* offset | status | a | b, MSB first */
} fw_row;
/* All pointers except state required. Supply FW_BLOCK_CAP rows. On invalid
   input no entry runs and neither state nor rows are touched. */
enum fw_result fw_run(const fw_entries *, void *state, const fw_fixture *,
                      fw_row *);
#ifdef __cplusplus
}
#endif
#endif
