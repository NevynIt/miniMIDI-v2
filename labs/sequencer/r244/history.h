#ifndef MM_HISTORY_H
#define MM_HISTORY_H
#include "memory.h"
#include "transport.h"
#if P05_VERSION != 1 || MM_MEMORY_VERSION != 1
#error Requires R228 and R207 v1
#endif
#ifdef __cplusplus
extern "C" {
#endif
#define P07_VERSION 1
enum { P07_ROWS = 128, P07_CELLS = 32, P07_BATCH = 16, P07_KEYS = 16, P07_SOURCES = 4 };
enum p07_result { P07_OK, P07_SHORT, P07_LOST, P07_UNKNOWN, P07_BAD };
typedef struct {
  uint8_t source, status, a, b;
} p07_midi;
typedef struct {
  uint8_t offset;
  p07_midi midi;
} p07_input;
typedef struct {
  uint64_t frame;
  p07_midi midi;
  uint8_t sustained;
} p07_row;
typedef struct {
  p07_row keys[P07_KEYS];
  uint8_t program[P07_SOURCES][16]; /* program + 1 */
  uint16_t pedal[P07_SOURCES];
  uint8_t count, unknown;
} p07_state;
typedef struct {
  uint64_t frame, serial;
  p07_state opening;
} p07_mark;
typedef struct {
  mm_cell *cells;
  p07_state live;
  p07_mark cuts[9];
  uint64_t epoch, next, written, boundary, phase;
  uint32_t rate;
  uint8_t head, count, running, num, den;
} p07_history;
typedef struct {
  uint64_t epoch, start, bar[9]; /* bar and row frames relative to start */
  uint32_t rate, count;
  p07_state opening; /* original absolute strike frames */
  p07_row rows[P07_ROWS];
} p07_take;
/* Single owner. Setup with known empty input. Separate, nonaliasing storage. */
bool p07_init(p07_history *, mm_arena *);
/* PB. Accepted consecutive P05 views only. Retry rejected blocks or reinitialize. */
int p07_capture(p07_history *, const p05_view *, const p07_input *, unsigned);
/* Control side, only with writer quiescent. Failure leaves destination intact. */
int p07_keep(const p07_history *, p07_take *);
#ifdef __cplusplus
}
#endif
#endif
