#ifndef MM210_CONTROL_H
#define MM210_CONTROL_H
#include "fw.h"
#if FW_VERSION != 1 || FW_FRAMES != 32
#error Requires FW-T05 v1
#endif
#ifdef __cplusplus
extern "C" {
#endif
#define HC_VERSION 1u
#define HC_MAX 25u /* 16 buttons, 4 gates, 4 contacts, disconnect */
typedef enum {
  HC_BUTTON = 1,
  HC_ENCODER,
  HC_REL,
  HC_AXIS,
  HC_CONTACT,
  HC_GATE,
  HC_CV,
  HC_DEVICE
} hc_kind;
typedef enum {
  HC_DOWN = 1,
  HC_UP,
  HC_DELTA,
  HC_VALUE,
  HC_MOVE,
  HC_LOST
} hc_action;
typedef enum {
  HC_BOOL = 1,
  HC_TICKS,
  HC_COUNTS,
  HC_U16,
  HC_UV,
  HC_ADC
} hc_unit;
typedef enum { HC_OK, HC_INVALID, HC_STALE, HC_TIME, HC_BUSY } hc_result;
typedef struct {
  uint32_t revision; /* immutable per device/channel. Zero means raw ADC. */
  uint16_t lo, hi;
  int32_t uv_lo, uv_hi;
} hc_cal;
typedef struct {
  uint64_t frame;
  uint32_t session;
  uint16_t device;
  uint8_t kind, id, action, unit, synthetic, clipped;
  int32_t value, y, raw;
  uint32_t calibration;
} hc_event;
typedef struct {
  unsigned count;
  hc_event events[HC_MAX];
} hc_batch;
typedef struct {
  uint32_t session;
  uint8_t offset, kind, id;
  int32_t x, y;     /* contact x,y or scalar x */
  uint8_t touching; /* HC_CONTACT */
} hc_report;
typedef struct {
  uint64_t last;
  uint32_t session, rate;
  uint16_t device, buttons;
  uint8_t online, gates, touches;
  uint16_t x[4], y[4];
} hc_port;
/* Zero-initialize before first use. Strictly increasing session per port. */
hc_result hc_attach(hc_port *, uint16_t device, uint32_t session,
                    uint32_t rate);
hc_result hc_input(hc_port *, const fw_clock *, hc_report, const hc_cal *,
                   hc_batch *);
hc_result hc_axis(hc_port *, const fw_clock *, hc_report, int32_t low,
                  int32_t high, hc_batch *);
/* Device reports with kind HC_DEVICE retire this session. */
typedef struct {
  uint64_t changed[16];
  uint32_t session;
  uint16_t raw;
  uint8_t armed;
} hc_bank;
/* Logical pressed bits in R162 order for the HAT. Invert active-low pins first.
 */
hc_result hc_buttons(hc_port *, hc_bank *, const fw_clock *, uint32_t session,
                     uint8_t offset, uint16_t pressed, hc_batch *);
/* A complete quadrature cycle gives one signed detent. */
typedef struct {
  uint32_t session;
  uint8_t ab, initialized, id;
  int8_t sum;
} hc_encoder;
hc_result hc_quadrature(hc_port *, hc_encoder *, const fw_clock *, hc_report,
                        hc_batch *);
#ifdef __cplusplus
}
#endif
#endif
