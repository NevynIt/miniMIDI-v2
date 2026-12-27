#include "fixture.h"
enum fw_result fw_run(const fw_entries *e, void *state, const fw_fixture *f,
                      fw_row *rows) {
  if (e->version != FW_VERSION || f->version != FW_FIXTURE_VERSION)
    return FW_BAD_VERSION;
  if (!e->pb || !e->rr || !e->call || !f->rate || f->first % FW_FRAMES ||
      !f->blocks || f->blocks > FW_BLOCK_CAP ||
      f->first > UINT64_MAX - f->blocks * FW_FRAMES)
    return FW_RANGE;
  if (f->count > FW_BLOCK_CAP * FW_EVENT_CAP)
    return FW_FULL;
  uint8_t counts[FW_BLOCK_CAP] = {0};
  for (uint32_t i = 0; i < f->count; i++) {
    const fw_stimulus *s = &f->input[i];
    if (s->frame < f->first || s->frame >= f->first + f->blocks * FW_FRAMES)
      return FW_RANGE;
    if (i && s->frame < f->input[i - 1].frame)
      return FW_ORDER;
    if (++counts[(s->frame - f->first) / FW_FRAMES] > FW_EVENT_CAP)
      return FW_FULL;
    fw_midi m = s->bytes;
    if (m.status < 128 || m.status >= 240 || m.a > 127 || m.b > 127 ||
        ((m.status >> 4 == 12 || m.status >> 4 == 13) && m.b))
      return FW_DATA;
  }
  uint32_t next = 0;
  for (uint32_t i = 0; i < f->blocks; i++) {
    fw_row *r = rows + i;
    fw_midi batch[FW_EVENT_CAP];
    fw_block view = {
        {f->first + i * FW_FRAMES, f->rate, FW_FRAMES}, batch, counts[i]};
    r->clock.first = view.clock.first;
    r->clock.rate = view.clock.rate;
    r->clock.frames = FW_FRAMES;
    r->count = view.count;
    for (uint32_t k = 0; k < FW_EVENT_CAP; k++) {
      r->events[k] = 0;
      if (k >= view.count)
        continue;
      const fw_stimulus *s = &f->input[next++];
      batch[k].status = s->bytes.status;
      batch[k].a = s->bytes.a;
      batch[k].b = s->bytes.b;
      r->events[k] = (uint32_t)(s->frame - r->clock.first) << 24 |
                     (uint32_t)batch[k].status << 16 |
                     (uint32_t)batch[k].a << 8 | batch[k].b;
    }
    r->pb = e->pb(state, &view);
    r->call = e->call(state, r->pb);
    r->rr = e->rr(state, &view.clock);
  }
  return FW_OK;
}
