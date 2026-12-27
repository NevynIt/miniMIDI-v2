#ifndef MM_PIXEL_V1_H
#define MM_PIXEL_V1_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define PX_VERSION 1u
#define PX_QUANTUM 256u
/* Row order from top left. PAGE packs 8 vertical dots, bit 0 at top.
 * MONO packs 8 horizontal dots, bit 7 at left. Stride is bytes per row/page. */
typedef enum {
  PX_MONO = 1,
  PX_PAGE,
  PX_565BE,
  PX_565LE,
  PX_RGB,
  PX_GRB
} px_format;
typedef enum { PX_OLED = 1, PX_STRIP, PX_MATRIX, PX_LCD } px_kind;
typedef enum {
  PX_OK = 0,
  PX_INVALID,
  PX_SHORT,
  PX_GEOMETRY,
  PX_OVERLAP,
  PX_IDLE,
  PX_MORE,
  PX_DONE
} px_result;
typedef struct {
  uint8_t *data;
  uint32_t bytes, stride;
  uint16_t width, height;
  uint8_t format, snake; /* reverse odd rows on RGB/GRB matrices */
} px_view;
typedef struct {
  px_view source;
  uint32_t id;
  uint16_t x, y; /* destination origin */
} px_job;
typedef struct {
  px_view target;
  px_job active, pending;
  uint32_t cursor, completed, last_id, replaced, skipped;
  uint8_t kind, limit, version;
} px_sink;

/* Caller owns buffers and serializes access. Validated getters and setters
 * use 0x00RRGGBB. Control objects must be separate from pixel storage. */
px_result px_check(const px_view *v);
px_result px_get(const px_view *v, uint16_t x, uint16_t y, uint32_t *rgb);
px_result px_put(const px_view *v, uint16_t x, uint16_t y, uint32_t rgb);
/* Configure fresh or quiescent storage. Limit 0..255 scales RGB outputs.
 * Submit immutable storage with a unique nonzero ID. Retain it until
 * last_id, replaced, or cancellation. Only pending work is coalesced. */
px_result px_init(px_sink *s, px_kind kind, const px_view *target,
                  uint8_t limit);
px_result px_submit(px_sink *s, const px_job *job);
px_result px_service(px_sink *s, uint32_t pixels);
void px_cancel(px_sink *s);
#ifdef __cplusplus
}
#endif
#endif
