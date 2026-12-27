#include "link.h"
#include "mix.h"
#include "transform.h"
#include <assert.h>
enum { N = 5, LEAD = 2 };
typedef struct {
  frame_source clock;
  frame_tick tick;
  transform225 transform;
} sender;
typedef struct {
  frame_source clock;
  frame_tick tick;
  _Alignas(64) mm_cell cells[4];
  mm_track track;
  e06_rx link;
} receiver;
static sender tx[N];
static receiver rx[N];
void init_lane(unsigned i) {
  receiver *r = rx + i;
  mm_arena a;
  assert(mm_init(&a, r->cells, 4) && mm_bind(&a, &r->track, 4, 3, 0));
  assert(e06_init(&r->link, &r->track, i, LEAD));
  assert(frame_start(&r->clock, 7, 0, 48000));
}
void restart(unsigned i, unsigned frame) {
  tx[i] = (sender){0};
  assert(frame_start(&tx[i].clock, 7, frame, 48000));
}
unsigned advance(unsigned i, unsigned frame, unsigned status) {
  sender *s = tx + i;
  assert(frame_next(&s->clock, &s->tick) && s->tick.block.first == frame);
  fw_block b = {.clock = s->tick.block};
  mc_window in = {
      .clock = b.clock, .count = !!status, .event = {{0, {status, 61, 90}}}};
  transform225 *p = &s->transform;
  p->rule = (rule225){.split = 128, .transpose = status == 144 ? -1 : 7};
  p->in[0] = &in;
  assert(pb225(p, &b) == 32);
  p->in[0] = 0;
  assert(p->out[0].count == !!status);
  if (!status)
    return 0;
  fw_midi m = p->out[0].event[0].data;
  assert(m.a == 60 && m.b == 90 && m.status == status);
  return m.status;
}
void encode_lane(unsigned i, unsigned gen, const int16_t *samples,
                 e06_wire *wire) {
  sender *s = tx + i;
  const mc_window *w = s->transform.out;
  e06_control c = {
      .version = gen, .values = {i, s->tick.block.first}, .count = w->count};
  if (c.count)
    c.midi[0] = w->event[0].data;
  assert(e06_encode(wire, &s->tick, i, LEAD, samples, &c));
}
void begin(unsigned i, unsigned frame) {
  receiver *r = rx + i;
  assert(frame_next(&r->clock, &r->tick) && r->tick.block.first == frame);
  assert(e06_begin(&r->link, &r->tick));
}
int receive(unsigned i, const e06_wire *wire) {
  return e06_receive(&rx[i].link, wire);
}
int consume(unsigned i, unsigned frame, unsigned gen, unsigned event,
            int16_t *samples) {
  e06_control c;
  int rc = e06_take(&rx[i].link, samples, &c);
  if (rc == E06_GAP) {
    assert(!gen && !c.version && !c.count);
    for (unsigned j = 0; j < 32; j++)
      assert(!samples[j]);
    return 0;
  }
  assert(rc == E06_OK && gen && c.version == gen && c.values[0] == i &&
         c.values[1] == frame);
  assert(c.count == !!event);
  if (event)
    assert(c.midi[0].status == event && c.midi[0].a == 60 && c.midi[0].b == 90);
  return 1;
}
void mix(unsigned frame, const int16_t *in, int16_t *out) {
  fw_block block = {.clock = {frame, 48000, 32}};
  p03_mix m = {.inputs = N, .outputs = 2, .output = {out, out + 32}};
  for (unsigned i = 0; i < N; i++) {
    m.input[i] = in + 32 * i;
    for (unsigned j = 0; j < 2; j++)
      m.target[j][i] = m.current[j][i] =
          i < 3 ? 4096 : (i == 3 + j ? 16384 : 0);
  }
  assert(p03_pb(&m, &block) == P03_OK && !m.clips[0] && !m.clips[1]);
}
