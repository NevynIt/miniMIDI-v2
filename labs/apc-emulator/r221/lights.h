#ifndef MM221_LIGHTS_H
#define MM221_LIGHTS_H
#include "mm_comm.h"
#include "pixel.h"
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
enum {
  KL_VERSION = 1,
  KL_CAP = 128,
  KL_GAP = 255,
  KL_LAMPS = 55,
  KL_BUDGET = 8
};
typedef enum { KL_PHYSICAL, KL_SOUNDING } kl_source;
/* Palette zero or strength zero clears. Optional second layer alternates at
   caller-supplied phase. Strength 1..127 selects a shared steady brightness. */
typedef struct {
  uint8_t primary, secondary, strength;
} kl_cell;
typedef struct {
  kl_cell notes[2][128];
} kl_state;
/* Logical top-left row order. Map entries are absolute pitches or KL_GAP. */
typedef struct {
  uint8_t width, height, source, reverse, map[KL_CAP];
} kl_view;
typedef struct {
  uint8_t palette, level;
} kl_light;
typedef struct {
  uint8_t width, height;
  kl_light cells[KL_CAP];
} kl_image;
uint8_t kl_pitch(uint8_t note);
uint8_t kl_drum(uint8_t family);
uint32_t kl_rgb(kl_light light);
bool kl_linear(kl_view *v, unsigned w, unsigned h, kl_source source,
               unsigned first, bool reverse);
bool kl_project(const kl_view *v, const kl_state *state, unsigned phase,
                kl_image *image);
px_result kl_pixels(const kl_image *image, const px_view *target);
/* Independent USB MIDI adapter. No pixel device or action interpreter.
   mono bits 0..7 tracks, 8..12 scenes, 13 Play, 14 Record. */
typedef struct {
  mc_session session;
  uint16_t sent[KL_LAMPS];
  uint8_t next;
} kl_apc;
void kl_attach(kl_apc *a, mc_session session);
mc_result kl_feedback(kl_apc *a, mc_link *link, fw_clock clock,
                      const kl_image *pads, uint16_t mono, uint16_t blink);
#ifdef __cplusplus
}
#endif
#endif
