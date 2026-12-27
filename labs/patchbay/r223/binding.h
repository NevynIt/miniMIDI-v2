#ifndef MM_L01_BINDING_H
#define MM_L01_BINDING_H
#include "clock.h"
#include "memory.h"
#if FW_VERSION != 1 || FW_FRAMES != 32 || FRAME_CLOCK_VERSION != 1 ||          \
    MM_MEMORY_VERSION != 1
#error incompatible L01 dependencies
#endif
#ifdef __cplusplus
extern "C" {
#endif
enum {
  L01_VERSION = 1,
  L01_PORTS = 16,
  L01_CHOICES = 4,
  L01_EVENTS = 16,
  L01_OPEN = 255
};
enum { L01_PCM = 1, L01_MIDI = 2 };
enum {
  L01_OK = 0,
  L01_INVALID,
  L01_TYPE,
  L01_ORDER,
  L01_FANIN,
  L01_BUSY,
  L01_CLOCK,
  L01_DISCONNECTED
};
typedef struct {
  uint8_t kind, rank;
} l01_port;
typedef struct {
  uint8_t source, sink;
} l01_edge;
typedef struct {
  uint8_t count;
  l01_edge edge[L01_PORTS];
} l01_choice;
typedef struct {
  uint8_t sources, sinks, choices;
  l01_port output[L01_PORTS], input[L01_PORTS];
  l01_choice choice[L01_CHOICES];
} l01_graph;
typedef struct {
  uint8_t sources, sinks, choices;
  uint8_t kind[L01_PORTS], map[L01_CHOICES][L01_PORTS];
} l01_plan;
typedef struct {
  const l01_plan *plan;
  uint64_t epoch, next, revision;
  uint32_t rate;
  uint8_t active, pending;
} l01_engine;
typedef struct {
  const l01_plan *plan;
  frame_tick tick;
  uint64_t revision;
  uint8_t active;
} l01_snapshot;
typedef struct {
  mm_track *pcm;
  const fw_block *midi;
} l01_payload;
typedef struct {
  mm_read lease;
  const int16_t *pcm;
  const fw_midi *events;
  uint32_t count, cursor;
  bool open;
} l01_view;

// Non-overlapping objects. Freeze plan after successful preparation.
int l01_prepare(l01_plan *, const l01_graph *);
int l01_start(l01_engine *, const l01_plan *, const frame_tick *first);
// FW-T05 callable. Single Engine owner serializes requests and boundaries.
uint32_t l01_request(void *engine, uint32_t choice);
int l01_boundary(l01_engine *, const frame_tick *, l01_snapshot *);
// Table indexed by source. Zero-init each view, close before advancing.
int l01_open(const l01_snapshot *, unsigned sink, const l01_payload *,
             unsigned count, l01_view *);
void l01_close(l01_view *);
#ifdef __cplusplus
}
#endif
#endif
