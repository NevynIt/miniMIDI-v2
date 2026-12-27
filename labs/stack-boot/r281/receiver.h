#pragma once
#include <stdint.h>
// One owned, aligned, inactive bank. Caller supplies a trusted local catalog.
typedef struct {
  uint32_t epoch, used, crc, expected, frame;
  uint8_t phase;
} Receiver;
enum { MUTED, COPY, VERIFIED, LIVE };
static inline int reject(Receiver *r) {
  r->phase = MUTED;
  return 0;
}
static inline int begin(Receiver *r, uint32_t epoch, uint32_t frame,
                        unsigned length, uint32_t expected) {
  if (!epoch || epoch <= r->epoch || length != 792 || (frame & 31))
    return reject(r);
  r->phase = COPY;
  r->epoch = epoch;
  r->frame = frame;
  r->used = 0;
  r->expected = expected;
  r->crc = ~0u;
  return 1;
}
static inline int feed(Receiver *r, volatile uint8_t *bank, uint32_t offset,
                       uint8_t v) {
  if (r->phase != COPY || offset != r->used || offset >= 792)
    return reject(r);
  bank[offset] = v;
  r->used++;
  r->crc ^= bank[offset];
  for (int i = 0; i < 8; i++)
    r->crc = (r->crc >> 1) ^ ((0u - (r->crc & 1)) & 0xedb88320u);
  return 1;
}
static inline int seal(Receiver *r) {
  if (r->phase != COPY || r->used != 792 || ~r->crc != r->expected)
    return reject(r);
  r->phase = VERIFIED;
  return 1;
}
static inline int grant(Receiver *r, uint32_t epoch, uint32_t frame) {
  if (r->phase != VERIFIED || epoch != r->epoch || frame != r->frame)
    return reject(r);
  r->phase = LIVE;
  return 1;
}
