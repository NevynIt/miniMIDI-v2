#include "player.h"

static int valid(const p06_window *w) {
  if (!w || w->version != P06_VERSION || w->count > P06_CAP || w->loop > 1 ||
      w->length < P05_QUARTER/64 || w->length > P05_QUARTER*256) return 0;
  for (unsigned i=0; i<w->count; i++) {
    const p06_cue *c = &w->cue[i];
    if (c->kind > P06_MIDI || c->tick >= w->length) return 0;
    if (c->kind == P06_MIDI) {
      uint32_t m = (uint32_t)c->value;
      if (m < 0x800000 || m >= 0xf00000 || (m & 0x8080) ||
          ((m>>20)==6 && (m & 255))) return 0;
    }
    if (i && (c->tick < c[-1].tick ||
        (c->tick == c[-1].tick && c->kind < c[-1].kind))) return 0;
  }
  return 1;
}

/* At most six probes for the lower bound. Stop before publishing a prefix. */
static int range(const p06_window *w, uint32_t first, uint32_t last,
                 unsigned k, p06_batch *b) {
  unsigned lo=0, hi=w->count;
  while (lo<hi) {
    unsigned mid=(lo+hi)/2;
    if (w->cue[mid].tick < first) lo=mid+1;
    else hi=mid;
  }
  for (; lo<w->count && w->cue[lo].tick<=last; lo++) {
    if (b->count == P06_CAP) return 0;
    p06_event *e=&b->event[b->count++];
    e->cue=w->cue[lo];
    e->offset=k;
  }
  return 1;
}

int p06_play(const p06_window *w, const p05_view *v, const mm_write *click,
             p06_batch *b) {
  if (!b) return P06_INVALID;
  b->count=0;
  if (!valid(w) || !v || v->time.block.frames != FW_FRAMES ||
      (v->time.block.rate != 48000 && v->time.block.rate != 44100)) return P06_INVALID;
  if (click && (!click->track || click->block != (v->time.block.first>>5)))
    return P06_TRACK;
  b->time=v->time;
  b->revision=w->revision;
  int16_t pulses[FW_FRAMES];
  const uint32_t hz=v->time.block.rate;
  for (unsigned k=0; k<FW_FRAMES; k++) {
    const p05_point *p=&v->at[k];
    if (p->crossed > 300000u*48 || p->crossed > p->phase ||
        !p->numerator || p->numerator > 32 || !p->denominator ||
        p->denominator > 32 || (p->denominator & (p->denominator-1))) {
      b->count=0;
      return P06_INVALID;
    }
    if (!p->running && k!=FW_FRAMES-1) {
      pulses[k]=0;
      continue;
    }
    uint64_t end=p->phase/hz;
    uint32_t local=w->loop ? end%w->length : end<w->length ? (uint32_t)end : w->length;
    if (k==FW_FRAMES-1) {
      b->cursor=local;
      b->running=p->running;
    }
    pulses[k]=0;
    if (!p->running) continue;
    /* R228 stores the open lower edge as a distance. A seek collapses
       it to zero. A fractional landing cannot synthesize a whole tick. */
    uint64_t begin=p->crossed ? (p->phase-p->crossed)/hz+1 : end;
    if (begin>end || (!p->crossed && end*hz!=p->phase)) continue;
    if (click) {
      uint32_t beat=4*P05_QUARTER/p->denominator;
      if (end%beat <= end-begin)
        pulses[k]=(end/beat)%p->numerator ? 6000 : 12000;
    }
    if (!w->count) continue;
    if (!w->loop) {
      if (begin<w->length && !range(w,begin,local,k,b)) goto full;
    } else {
      /* Shortest loop 45000 ticks, fastest frame <327 ticks. */
      uint32_t width=(uint32_t)(end-begin);
      if (width>local && !range(w,w->length+local-width,w->length-1,k,b)) goto full;
      if (!range(w,width>local ? 0 : local-width,local,k,b)) goto full;
    }
  }
  if (click) {
    int16_t *dst=mm_output(click,0);
    for (unsigned k=0;k<FW_FRAMES;k++) dst[k]=pulses[k];
  }
  return w->count ? P06_OK : P06_EMPTY;
full:
  b->count=0;
  return P06_FULL;
}
