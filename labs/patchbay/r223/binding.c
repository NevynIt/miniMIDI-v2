#include "binding.h"
int l01_prepare(l01_plan *p, const l01_graph *g) {
  if (!p || !g || !g->sources || g->sources > L01_PORTS || !g->sinks ||
      g->sinks > L01_PORTS || !g->choices || g->choices > L01_CHOICES)
    return L01_INVALID;
  for (unsigned i = 0; i < g->sources; i++)
    if (g->output[i].kind != L01_PCM && g->output[i].kind != L01_MIDI)
      return L01_TYPE;
  for (unsigned i = 0; i < g->sinks; i++)
    if (g->input[i].kind != L01_PCM && g->input[i].kind != L01_MIDI)
      return L01_TYPE;
  for (unsigned i = 0; i < g->choices; i++) {
    const l01_choice *c = &g->choice[i];
    if (c->count > L01_PORTS)
      return L01_INVALID;
    unsigned occupied = 0;
    for (unsigned j = 0; j < c->count; j++) {
      unsigned a = c->edge[j].source, b = c->edge[j].sink;
      if (a >= g->sources || b >= g->sinks)
        return L01_INVALID;
      if (g->output[a].kind != g->input[b].kind)
        return L01_TYPE;
      if (g->output[a].rank >= g->input[b].rank)
        return L01_ORDER;
      if (occupied & (1u << b))
        return L01_FANIN;
      occupied |= 1u << b;
    }
  }
  // Commit only after the last alternative passes.
  p->sources = g->sources;
  p->sinks = g->sinks;
  p->choices = g->choices;
  for (unsigned i = 0; i < g->sources; i++)
    p->kind[i] = g->output[i].kind;
  for (unsigned i = 0; i < g->choices; i++) {
    for (unsigned j = 0; j < g->sinks; j++)
      p->map[i][j] = L01_OPEN;
    const l01_choice *c = &g->choice[i];
    for (unsigned j = 0; j < c->count; j++)
      p->map[i][c->edge[j].sink] = c->edge[j].source;
  }
  return L01_OK;
}
static bool valid(const frame_tick *t) {
  return t && t->block.rate && t->block.frames == FW_FRAMES &&
         !(t->block.first % FW_FRAMES) &&
         t->block.first <= UINT64_MAX - FW_FRAMES;
}
int l01_start(l01_engine *e, const l01_plan *p, const frame_tick *t) {
  if (!e || !p || !p->choices || p->choices > L01_CHOICES)
    return L01_INVALID;
  if (!valid(t))
    return L01_CLOCK;
  e->plan = p;
  e->epoch = t->epoch;
  e->next = t->block.first;
  e->rate = t->block.rate;
  e->revision = 1;
  e->active = 0;
  e->pending = L01_OPEN;
  return L01_OK;
}
uint32_t l01_request(void *state, uint32_t choice) {
  l01_engine *e = state;
  if (!e || !e->plan || choice >= e->plan->choices)
    return L01_INVALID;
  if (e->pending != L01_OPEN)
    return L01_BUSY;
  if (choice != e->active)
    e->pending = (uint8_t)choice;
  return L01_OK;
}
int l01_boundary(l01_engine *e, const frame_tick *t, l01_snapshot *out) {
  if (!e || !e->plan || !out)
    return L01_INVALID;
  if (!valid(t) || t->epoch != e->epoch || t->block.first != e->next ||
      t->block.rate != e->rate)
    return L01_CLOCK;
  if (e->pending != L01_OPEN) {
    e->active = e->pending;
    e->pending = L01_OPEN;
    e->revision++;
  }
  e->next += FW_FRAMES;
  out->plan = e->plan;
  out->active = e->active;
  out->revision = e->revision;
  out->tick.epoch = t->epoch;
  out->tick.block.first = t->block.first;
  out->tick.block.frames = FW_FRAMES;
  out->tick.block.rate = e->rate;
  return L01_OK;
}
int l01_open(const l01_snapshot *s, unsigned sink, const l01_payload *data,
             unsigned count, l01_view *v) {
  if (!s || !s->plan || !v || !data || sink >= s->plan->sinks ||
      count < s->plan->sources || s->active >= s->plan->choices)
    return L01_INVALID;
  if (v->open)
    return L01_BUSY;
  unsigned src = s->plan->map[s->active][sink];
  if (src == L01_OPEN)
    return L01_DISCONNECTED;
  const fw_clock *clock = &s->tick.block;
  if (s->plan->kind[src] == L01_PCM) {
    if (!data[src].pcm)
      return L01_TYPE;
    if (!mm_reader(data[src].pcm, &v->lease))
      return L01_BUSY;
    if (v->lease.block != clock->first / FW_FRAMES) {
      mm_release(&v->lease);
      return L01_CLOCK;
    }
    v->pcm = mm_input(&v->lease, 0);
    v->count = FW_FRAMES;
  } else {
    const fw_block *b = data[src].midi;
    if (!b || b->count > L01_EVENTS || (b->count && !b->events))
      return L01_INVALID;
    if (b->clock.first != clock->first || b->clock.rate != clock->rate ||
        b->clock.frames != FW_FRAMES)
      return L01_CLOCK;
    v->events = b->events;
    v->count = b->count;
  }
  v->cursor = 0;
  v->open = true;
  return L01_OK;
}
void l01_close(l01_view *v) {
  if (v->lease.track)
    mm_release(&v->lease);
  v->pcm = 0;
  v->events = 0;
  v->count = 0;
  v->cursor = 0;
  v->open = false;
}
