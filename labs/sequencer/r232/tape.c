#include "tape.h"
#define NONE 3u

static int valid(const frame_tick *t) {
  return t && t->block.rate && t->block.frames == FW_FRAMES &&
         !(t->block.first%FW_FRAMES) && t->block.first <= UINT64_MAX-FW_FRAMES;
}

int p21_init(p21_tape *s, mm_arena *a, const frame_tick *t, uint32_t frames) {
  if (!s || !a || !valid(t) || frames<FW_FRAMES || frames>P21_MAX_FRAMES) return P21_RANGE;
  uint32_t cells=(frames+FW_FRAMES-1)/FW_FRAMES;
  mm_cell *base=mm_reserve(a,6*cells);
  if (!base) return P21_SPACE;
  s->base=base;
  s->epoch=t->epoch;
  s->next=t->block.first;
  s->rate=t->block.rate;
  s->frames=frames;
  s->cells=cells;
  s->serial=s->head=s->running=s->queued=0;
  s->active=s->parent=s->writing=NONE;
  s->gain=10000;
  return P21_OK;
}

const p21_take *p21_current(const p21_tape *s) {
  return s && s->active<NONE ? &s->bank[s->active] : 0;
}

static void stop(p21_tape *s) {
  s->queued=s->running=s->head=0;
  s->writing=NONE;
}

static int command(p21_tape *s,unsigned op,unsigned gain) {
  if (op==P21_NONE) return P21_OK;
  if (op==P21_STOP) { stop(s); return P21_OK; }
  if (op>P21_STOP || (op==P21_DUB && gain>10000)) return P21_RANGE;
  if (s->writing!=NONE || s->queued) return P21_BUSY;
  if (op==P21_PLAY) {
    if (s->active==NONE) return P21_EMPTY;
    if (s->running) return P21_BUSY;
    s->running=1;
  } else if (op==P21_UNDO) {
    if (s->parent==NONE) return P21_EMPTY;
    s->queued=op;
  } else {
    if (s->serial==UINT32_MAX) return P21_RANGE;
    if (op==P21_CAPTURE && s->active!=NONE) return P21_BUSY;
    if (op==P21_DUB && !s->running) return P21_EMPTY;
    s->running=1;
    s->queued=op;
    s->gain=op==P21_CAPTURE?10000:gain;
  }
  return P21_OK;
}

static void boundary(p21_tape *s,uint64_t frame) {
  if (s->queued==P21_UNDO) {
    s->active=s->parent;
    s->parent=NONE;
  } else {
    unsigned i=0;
    while (i==s->active || i==s->parent) ++i;
    s->writing=i;
    mm_cell *l=s->base+i*2*s->cells;
    s->bank[i]=(p21_take){s->epoch,frame,++s->serial,s->frames,s->rate,0,l,l+s->cells};
  }
  s->queued=P21_NONE;
}

/* R15/R160 integer feedback, truncate toward zero, count each clipped side. */
static int16_t mix(int dry,int old,int gain,uint32_t *clips) {
  int x=dry+old*gain/10000;
  if (x>32767) { ++*clips; return 32767; }
  if (x< -32768) { ++*clips; return -32768; }
  return (int16_t)x;
}

int p21_block(p21_tape *s,const frame_tick *t,const mm_read *left,const mm_read *right,
              const mm_write *out_l,const mm_write *out_r,unsigned op,unsigned gain) {
  if (!s || !valid(t) || s->epoch!=t->epoch || s->rate!=t->block.rate ||
      s->next!=t->block.first) return P21_CLOCK;
  uint64_t b=t->block.first/FW_FRAMES;
  if (!out_l || !out_r || !out_l->track || !out_r->track || out_l->track==out_r->track ||
      out_l->block!=b || out_r->block!=b || (!left)!=(!right) ||
      (left && (!left->track || !right->track || left->block!=b || right->block!=b)))
    return P21_LEASE;
  int rc=command(s,op,gain);
  if (rc) return rc;
  const int16_t *in[2]={left?mm_input(left,0):0,right?mm_input(right,0):0};
  int16_t *out[2]={mm_output(out_l,0),mm_output(out_r,0)};
  uint32_t monitorClips=0;
  for (unsigned k=0;k<FW_FRAMES;k++) {
    if (!s->head && s->queued) boundary(s,s->next+k);
    if (s->writing!=NONE && !left) {
      stop(s);
      rc=P21_STARVED;
    }
    if (!s->running) {
      out[0][k]=out[1][k]=0;
      continue;
    }
    unsigned cell=s->head/FW_FRAMES, pos=s->head%FW_FRAMES;
    for (unsigned ch=0;ch<2;ch++) {
      int dry=left?in[ch][k]:0;
      int old=s->active==NONE?0:s->base[(s->active*2+ch)*s->cells+cell].pcm[pos];
      int print=s->writing!=NONE;
      int16_t x=mix(dry,old,print?(int)s->gain:10000,
                    print?&s->bank[s->writing].clips:&monitorClips);
      out[ch][k]=x;
      if (print) s->base[(s->writing*2+ch)*s->cells+cell].pcm[pos]=x;
    }
    if (++s->head==s->frames) {
      s->head=0;
      if (s->writing!=NONE) {
        s->parent=s->active;
        s->active=s->writing;
        s->writing=NONE;
      }
    }
  }
  s->next+=FW_FRAMES;
  return rc;
}
