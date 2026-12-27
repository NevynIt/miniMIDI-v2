#ifndef HID239_H
#define HID239_H
#include "control.h"
#include "values.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
  uint16_t dead;
  uint8_t low, center, high, step, cc, invert;
} xy_axis;
typedef struct {
  xy_axis axis[2];
  uint8_t channel, note, velocity, button, contact, hold;
} xy_config;
typedef struct {
  xy_config config;
  uint32_t session;
  uint16_t device;
  uint8_t online;
} xy_mapper;
typedef struct {
  uint64_t frame;
  uint16_t device;
  uint32_t session;
  unsigned count;
  fw_midi midi[3];
} xy_output;
extern const spec224 xy_slots[3];
bool xy_bind(xy_mapper *, const xy_config *, const hc_port *);
result224 xy_apply(xy_mapper *, bank224 *, const hc_batch *, uint32_t order,
                   xy_output *);
#ifdef __cplusplus
}
#endif
#endif
