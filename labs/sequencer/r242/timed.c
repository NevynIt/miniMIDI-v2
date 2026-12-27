#include "timed.h"

static int note(mc_event e) {
  return e.cable<16 && e.data.status>=128 && e.data.status<160 &&
         e.data.a<128 && e.data.b<128;
}
static int on(mc_event e) {return e.data.status>=144 && e.data.b;}
static int clock_ok(const frame_tick *t) {
  return t && (t->block.rate==48000 || t->block.rate==44100) &&
         t->block.frames==32 && !(t->block.first&31) && t->block.first<=UINT64_MAX-32;
}
int p02_init(p02_state *s,const frame_tick *t,p02_config c) {
  if (!s || !clock_ok(t)) return P02_CLOCK;
  uint32_t min=c.frames?32:12000;
  if (c.frames>1 || c.mode>P02_HIT || c.order>P02_OCTAVES || c.taps>4 ||
      c.interval<min || c.gate<min || (c.taps && c.delay<min) ||
      (c.mode==P02_AUTO && (!note(c.root)||!on(c.root)))) return P02_INVALID;
  s->config=c;
  s->epoch=t->epoch; s->next=t->block.first; s->rate=t->block.rate;
  s->unit=c.frames?1:s->rate;
  s->time=s->step_due=s->step=0;
  s->held=s->count=s->peak=s->running=0;
  s->enabled=1;
  return P02_OK;
}

static void reset(p02_state *s,int enabled) {
  s->enabled=enabled;
  s->held=s->step=0;
  s->step_due=s->time;
}
static void emit(p02_batch *out,unsigned k,mc_event e) {
  unsigned i=out->midi.count++;
  out->midi.event[i]=e;
  out->offset[i]=k;
}
/* Due times use modular elapsed units. All horizons fit below 2^63.
   Drain before inserting, so remaining distances are positive. */
static void reserve(p02_state *s,uint64_t delta,mc_event e) {
  unsigned i=s->count++;
  while(i && s->queue[i-1].due-s->time>delta) {
    s->queue[i]=s->queue[i-1];
    --i;
  }
  s->queue[i]=(p02_pending){s->time+delta,e};
  if (s->count>s->peak) s->peak=s->count;
}
static void drain(p02_state *s,p02_batch *out,unsigned k) {
  unsigned i=0;
  while(i<s->count && s->time-s->queue[i].due < (UINT64_C(1)<<63)) {
    emit(out,k,s->queue[i].event);
    ++i;
  }
  if (i) {
    s->count-=i;
    for(unsigned j=0;j<s->count;j++) s->queue[j]=s->queue[j+i];
  }
}

/* Reserve all pairs before emitting anything. The batch also reserves
   space for every obligation present at block entry. */
static void strike(p02_state *s,p02_batch *out,unsigned k,mc_event e,
                   unsigned *room,const int16_t *mod) {
  unsigned need=1+2*s->config.taps;
  if (s->count+need>P02_CAP || *room<1u+(mod!=0)) {++out->refused;return;}
  if (mod) {
    mc_event cc={e.cable,{176|(e.data.status&15),74,(uint8_t)((mod[k]+32768)/512)}};
    emit(out,k,cc);
    --*room;
  }
  mc_event off={e.cable,{128|(e.data.status&15),e.data.a,0}};
  uint64_t gate=s->config.gate*s->unit;
  reserve(s,gate,off);
  emit(out,k,e);
  --*room;
  for(unsigned i=1;i<=s->config.taps;i++) {
    uint64_t d=s->unit*s->config.delay*i;
    e.data.b=e.data.b>1?e.data.b*2/3:1;
    reserve(s,d,e);
    reserve(s,d+gate,off);
  }
}

/* Insertion order breaks pitch ties across channels/cables. */
static void key(p02_state *s,mc_event e,p02_batch *out) {
  unsigned i=0;
  for(;i<s->held;i++) {
    mc_event a=s->keys[i];
    if (a.cable==e.cable && a.data.a==e.data.a && !((a.data.status^e.data.status)&15)) break;
  }
  if (!on(e)) {
    if (i<s->held) {
      --s->held;
      for(;i<s->held;i++) s->keys[i]=s->keys[i+1];
    }
    return;
  }
  if (i<s->held) return;
  if (i==P02_CAP) {++out->refused;return;}
  if (!s->held) {s->step=0;s->step_due=s->time;}
  while(i && s->keys[i-1].data.a>e.data.a) {
    s->keys[i]=s->keys[i-1];--i;
  }
  s->keys[i]=e;
  ++s->held;
}
static mc_event pick(const p02_state *s) {
  unsigned n=s->held, i=s->step%n;
  if (s->config.order==P02_DOWN) i=n-1-i;
  if (s->config.order==P02_BOUNCE && n>1) {
    i=s->step%(2*n-2);
    if(i>=n)i=2*n-2-i;
  }
  if (s->config.order!=P02_OCTAVES) return s->keys[i];
  mc_event e=s->keys[(s->step/2)%n];
  if(s->step&1)e.data.a=e.data.a>115?127:e.data.a+12;
  return e;
}

int p02_block(p02_state *s,const p05_view *v,const mc_window *in,
              const uint8_t *offset,const mm_read *mod,p02_batch *out) {
  if (!s || !v || !out || !clock_ok(&v->time) || v->time.epoch!=s->epoch ||
      v->time.block.first!=s->next || v->time.block.rate!=s->rate) return P02_CLOCK;
  if (mod && (!mod->track || mod->block!=(s->next>>5) || s->config.mode!=P02_AUTO))
    return P02_INVALID;
  if (in) {
    if (in->clock.first!=s->next || in->clock.rate!=s->rate ||
        in->clock.frames!=32 || in->count>MC_EVENTS) return P02_INVALID;
    for(unsigned i=0;i<in->count;i++) {
      mc_event e=in->event[i];
      int local=e.cable<16 && (e.data.status==250 || e.data.status==252) &&
                !e.data.a && !e.data.b;
      if ((!local && !note(e)) || (offset && (offset[i]>=32 ||
          (i && offset[i]<offset[i-1])))) return P02_INVALID;
    }
  }
  const int16_t *pcm=mod?mm_input(mod,0):0;
  out->midi.clock=v->time.block;
  out->midi.count=out->refused=0;
  unsigned pos=0,room=MC_EVENTS-s->count;
  uint64_t period=s->unit*s->config.interval;
  for(unsigned k=0;k<32;k++) {
    const p05_point *p=&v->at[k];
    int stopped=s->running && !p->running;
    if (p->running!=s->running) {
      s->running=p->running;
      if (!s->running) reset(s,0);
      else {s->enabled=1;s->step=0;s->step_due=s->time;}
    }
    drain(s,out,k);
    unsigned first=pos;
    while(in && pos<in->count && (offset?offset[pos]:0)==k) {
      mc_event e=in->event[pos++];
      if (e.data.status==250 || e.data.status==252) {
        stopped=e.data.status==252;
        reset(s,!stopped);
        first=pos;
        continue;
      }
      /* A later physical strike can start live playing while parked. */
      if (!stopped && !s->running && on(e) && s->config.mode!=P02_AUTO)
        s->enabled=1;
      if (!s->enabled) continue;
      if (s->config.mode==P02_ARP) key(s,e,out);
    }
    if (s->enabled && s->config.mode==P02_HIT) {
      for (unsigned j=first;j<pos;j++)
        if (on(in->event[j])) strike(s,out,k,in->event[j],&room,0);
    }
    if (s->enabled && (s->config.mode==P02_AUTO || s->held)) {
      int due;
      if (p->running && !s->config.frames) {
        uint64_t phase=p->phase%period;
        due=p->crossed?phase<p->crossed:!phase;
      } else due=s->time-s->step_due < (UINT64_C(1)<<63);
      if (due) {
        mc_event e=s->config.mode==P02_AUTO?s->config.root:pick(s);
        strike(s,out,k,e,&room,pcm);
        s->step_due+=period;
        ++s->step;
      }
    }
    s->time+=s->config.frames?1:p->speed*48u;
  }
  s->next+=32;
  out->high=s->peak;
  return out->refused?P02_LIMIT:P02_OK;
}
