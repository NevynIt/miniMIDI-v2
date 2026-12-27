#include "transport.h"

static int valid(const frame_tick *t) {
  return t && t->block.frames == FW_FRAMES && !(t->block.first % FW_FRAMES) &&
         t->block.first <= UINT64_MAX-FW_FRAMES &&
         (t->block.rate == 48000 || t->block.rate == 44100);
}

int p05_init(p05_state *s, const frame_tick *t) {
  if (!s || !valid(t)) return P05_CLOCK;
  s->epoch = t->epoch;
  s->next = t->block.first;
  s->rate = t->block.rate;
  s->pos = (p05_point){0,120000,0,4,4,0,P05_INTERNAL};
  s->target = 120000;
  s->count = s->head = s->slew = 0;
  return P05_OK;
}

/* Meter uses the high byte for beats per bar and low byte for note value. */
static int allowed(p05_event e) {
  uint64_t v = e.value;
  switch (e.op) {
  case P05_TEMPO: return v >= 20000 && v <= 300000;
  case P05_METER: return (v>>8) >= 1 && (v>>8) <= 32 && (v&255) &&
                        (v&255) <= 32 && !((v&255) & ((v&255)-1));
  case P05_SEEK: return v <= UINT64_C(1000000)*P05_QUARTER;
  case P05_SPP: return v <= 16383;
  case P05_START: case P05_STOP: case P05_CONTINUE:
  case P05_PULSE: case P05_REWIND: return !v;
  default: return 0;
  }
}

/* R47 follower, measured over six MIDI clock intervals. 48 kHz thresholds
   from Sequencer::pulse and cycle, scaled for 44.1 kHz. */
static void pulse(p05_state *s, uint64_t now) {
  if (s->count) {
    uint64_t gap = now - s->pulses[s->head ? s->head-1 : 5];
    if (gap < (s->rate == 48000 ? 380u : 350u)) return;
    if (gap > s->rate/8) s->count = 0;
  }
  if (s->count == 6) {
    uint32_t interval = (uint32_t)(now - s->pulses[s->head]);
    uint32_t target = (s->rate*15000u + interval/2)/interval;
    s->target = target < 20000 ? 20000 : target > 300000 ? 300000 : target;
    if (s->pos.sync != P05_FOLLOW) s->slew = 0;
    s->pos.sync = P05_FOLLOW;
  } else ++s->count;
  s->pulses[s->head] = now;
  if (++s->head == 6) s->head = 0;
}

static void apply(p05_state *s, p05_event e, uint64_t now) {
  p05_point *p = &s->pos;
  switch (e.op) {
  case P05_TEMPO:
    p->speed = s->target = (uint32_t)e.value;
    p->sync = P05_INTERNAL;
    s->count = 0;
    break;
  case P05_METER:
    p->numerator = e.value>>8;
    p->denominator = e.value&255;
    break;
  case P05_STOP: p->running = 0; break;
  case P05_CONTINUE: p->running = 1; break;
  case P05_START: case P05_REWIND:
    p->running = e.op == P05_START;
    p->phase = p->crossed = 0;
    break;
  case P05_SEEK: case P05_SPP:
    p->phase = e.value*(e.op == P05_SPP ? P05_QUARTER/4 : 1)*s->rate;
    p->crossed = 0;
    break;
  case P05_PULSE: pulse(s,now); break;
  }
}

int p05_block(p05_state *s, const frame_tick *t, const p05_event *events,
              unsigned n, p05_view *out) {
  if (!s || !out || !valid(t) || s->epoch != t->epoch ||
      s->next != t->block.first || s->rate != t->block.rate) return P05_CLOCK;
  if (n > P05_CAP) return P05_FULL;
  if (n && !events) return P05_INVALID;
  for (unsigned i=0; i<n; ++i)
    if (events[i].offset >= FW_FRAMES || (i && events[i].offset < events[i-1].offset)
        || !allowed(events[i])) return P05_INVALID;
  if (s->pos.phase > UINT64_MAX - UINT64_C(32)*300000*48) return P05_END;
  out->time = *t;
  unsigned i = 0;
  p05_point *p = &s->pos;
  for (unsigned k=0; k<FW_FRAMES; ++k) {
    uint64_t now = s->next+k;
    if (p->sync == P05_FOLLOW &&
        now - s->pulses[s->head ? s->head-1 : 5] >= s->rate*3/20) {
      p->sync = P05_FREE;
      s->count = 0;
    }
    while (i<n && events[i].offset == k) apply(s,events[i++],now);
    if (p->sync == P05_FOLLOW && !s->slew) {
      int diff = (int)s->target-(int)p->speed;
      p->speed = (uint32_t)((int)p->speed + (diff < -500 ? -500 : diff > 500 ? 500 : diff));
      s->slew = (s->rate+100)/200;
    }
    if (s->slew) --s->slew;
    out->at[k] = *p;
    if (p->running) {
      p->crossed = p->speed*48;
      p->phase += p->crossed;
    }
  }
  s->next += FW_FRAMES;
  return P05_OK;
}

p05_score p05_position(const p05_view *v, unsigned k) {
  const p05_point *p = &v->at[k];
  uint64_t tick = p->phase/v->time.block.rate;
  uint32_t unit = (P05_QUARTER*4)/p->denominator;
  uint64_t beat = tick/unit;
  return (p05_score){tick, beat/p->numerator, beat%p->numerator, tick%unit};
}

int p05_due(const p05_view *v, unsigned k, uint64_t tick) {
  const p05_point *p = &v->at[k];
  if (!p->running || tick > UINT64_MAX/v->time.block.rate) return 0;
  uint64_t at = tick*v->time.block.rate;
  return at <= p->phase && (p->crossed ? p->phase-at < p->crossed : at == p->phase);
}
