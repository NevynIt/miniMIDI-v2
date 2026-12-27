#include "edit.h"

static int legal(const l04_score *s, const l04_row *r) {
  const p06_cue *c=&r->cue;
  if (!r->id || r->pattern>=L04_PATTERNS ||
      c->tick>=s->length[r->pattern] || c->kind>P06_MIDI) return 0;
  if (c->kind!=P06_MIDI) return 1;
  uint32_t m=(uint32_t)c->value;
  return m>=0x800000 && m<0xf00000 && !(m&0x8080) && ((m>>20)!=6 || !(m&255));
}

int l04_put(l04_score *s,l04_row r,int replace) {
  if (!s || s->count>L04_ROWS || !legal(s,&r)) return L04_INVALID;
  unsigned i=0;
  while (i<s->count && s->row[i].id!=r.id) ++i;
  if ((i<s->count)!=!!replace) return L04_INVALID;
  if (i==L04_ROWS) return L04_FULL;
  s->row[i]=r;
  if (i==s->count) ++s->count;
  return L04_OK;
}

int l04_record(l04_score *s,uint32_t id,uint64_t frame,uint8_t pattern,
               uint32_t tick,uint16_t source,fw_midi msg) {
  l04_row row={frame,id,{tick,P06_MIDI_WORD(msg.status,msg.a,msg.b),source,P06_MIDI},pattern};
  return l04_put(s,row,0);
}

int l04_remove(l04_score *s,uint32_t id) {
  if (!s || s->count>L04_ROWS) return L04_INVALID;
  for (unsigned i=0;i<s->count;i++) if (s->row[i].id==id) {
    --s->count;
    for (;i<s->count;i++) s->row[i]=s->row[i+1];
    return L04_OK;
  }
  return L04_EMPTY;
}

int l04_export(const l04_score *s,unsigned i,l04_row *out) {
  if (!s || !out || i>=s->count || i>=L04_ROWS) return L04_INVALID;
  *out=s->row[i];
  return L04_OK;
}

int l04_init(l04_editor *e,mm_arena *a,uint64_t epoch) {
  if (!e || !a || !aq_init(&e->queue,a)) return L04_INVALID;
  e->epoch=epoch;
  e->serial=0;
  e->active=e->parent=e->pending=L04_NONE;
  return L04_OK;
}

const l04_bank *l04_current(const l04_editor *e) {
  return e->active==L04_NONE ? 0 : &e->bank[e->active];
}

int l04_submit(l04_editor *e,const l04_score *s,uint64_t due) {
  if (e->pending!=L04_NONE) return L04_BUSY;
  if (due%FW_FRAMES || e->serial==UINT32_MAX) return L04_INVALID;
  int undo=!s;
  if (undo) {
    if (e->parent==L04_NONE) return L04_EMPTY;
    s=&e->bank[e->parent].score;
  }
  if (!s->slots || s->slots>L04_PATTERNS || s->loop>1 || s->count>L04_ROWS)
    return L04_INVALID;
  unsigned i=0;
  while (i==e->active || i==e->parent) ++i;
  l04_bank *b=&e->bank[i];
  b->score=*s;
  aq_request req={e->serial+1,L04_VERSION,0,sizeof *b};
  aq_status rc=aq_submit_span(&e->queue,req,(unsigned char *)b,sizeof *b,&e->token);
  if (rc!=AQ_ACCEPTED) return rc==AQ_BUSY?L04_BUSY:L04_FAILED;
  ++e->serial;
  e->pending=i;
  e->due=due;
  e->undo=undo;
  return L04_OK;
}

int l04_cancel(l04_editor *e) {
  if (e->pending==L04_NONE) return L04_EMPTY;
  return aq_cancel(&e->queue,e->token)==AQ_ACCEPTED ? L04_OK : L04_FAILED;
}

static int finish(l04_editor *e,l04_worker *w,int result) {
  w->busy=0;
  if (aq_finish(&e->queue,w->job.token,result==L04_OK?sizeof(l04_bank):0)!=AQ_ACCEPTED)
    return L04_FAILED;
  return result;
}

static int insert(p06_window *out,p06_cue c) {
  if (out->count==P06_CAP) return L04_FULL;
  unsigned i=out->count++;
  while (i) {
    const p06_cue *prev=&out->cue[i-1];
    if (prev->tick<c.tick || (prev->tick==c.tick && prev->kind<=c.kind)) break;
    out->cue[i]=*prev;
    --i;
  }
  out->cue[i]=c;
  return L04_OK;
}

int l04_step(l04_editor *e,l04_worker *w) {
  if (!w->busy) {
    if (aq_take(&e->queue,&w->job)!=AQ_ACCEPTED) return L04_EMPTY;
    w->busy=1;
    w->base=w->slot=w->index=0;
    l04_bank *b=(l04_bank *)w->job.data;
    b->window.version=P06_VERSION;
    b->window.revision=w->job.request.session;
    b->window.loop=b->score.loop;
    b->window.count=0;
  }
  if (aq_cancelled(&e->queue,w->job.token)) return finish(e,w,L04_CANCELLED);
  l04_bank *b=(l04_bank *)w->job.data;
  const l04_score *s=&b->score;
  for (unsigned budget=8;budget;--budget) {
    unsigned p=s->order[w->slot];
    if (p>=L04_PATTERNS || s->length[p]<P05_QUARTER/64 ||
        s->length[p]>P05_QUARTER*256-w->base) return finish(e,w,L04_INVALID);
    if (w->index==s->count) {
      w->base+=s->length[p];
      w->index=0;
      if (++w->slot==s->slots) {
        b->window.length=w->base;
        return finish(e,w,L04_OK);
      }
      continue;
    }
    const l04_row *r=&s->row[w->index++];
    if (!w->slot) {
      if (!legal(s,r)) return finish(e,w,L04_INVALID);
      for (unsigned j=0;j+1<w->index;j++)
        if (s->row[j].id==r->id) return finish(e,w,L04_INVALID);
    }
    if (r->pattern!=p) continue;
    p06_cue c=r->cue;
    c.tick+=w->base;
    if (insert(&b->window,c)) return finish(e,w,L04_FULL);
  }
  return L04_MORE;
}

int l04_apply(l04_editor *e,const frame_tick *t) {
  if (e->pending==L04_NONE) return L04_EMPTY;
  if (!t || t->epoch!=e->epoch || t->block.first%FW_FRAMES ||
      t->block.frames!=FW_FRAMES) return L04_INVALID;
  aq_range range;
  aq_status rc=aq_poll(&e->queue,e->token,&range);
  if (rc==AQ_BUSY) return L04_BUSY;
  if (rc==AQ_READY && t->block.first<e->due) return L04_EARLY;
  if (aq_retire(&e->queue,e->token)!=AQ_ACCEPTED) return L04_FAILED;
  unsigned i=e->pending;
  e->pending=L04_NONE;
  if (rc==AQ_CANCELLED) return L04_CANCELLED;
  if (rc!=AQ_READY || range.session!=e->serial || range.length!=sizeof(l04_bank) ||
      range.data!=(unsigned char *)&e->bank[i]) return L04_FAILED;
  e->parent=e->undo ? L04_NONE : e->active;
  e->active=i;
  return L04_OK;
}
