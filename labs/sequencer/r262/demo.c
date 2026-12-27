#include "edit.h"
/* The UI advances one complete simulated bar per render. */
static l04_editor ed;
static l04_worker work;
static l04_score draft;
static frame_source clock;
static p05_state song;
static p05_view view;
static p06_batch batch;
static int rows[32][5];
_Alignas(64) static mm_cell pool[AQ_DEPTH];

static int note(unsigned id,unsigned pattern,unsigned step,unsigned pitch) {
  l04_row r={step*6000,id,{step*(P05_QUARTER/4),P06_MIDI_WORD(144,pitch,96),0,P06_MIDI},pattern};
  return l04_put(&draft,r,0);
}
int init(void) {
  mm_arena a;
  if (!mm_init(&a,pool,AQ_DEPTH) || l04_init(&ed,&a,7) ||
      !frame_start(&clock,7,0,48000) || p05_init(&song,&clock.next)) return -1;
  work.busy=0;
  draft.count=0;
  draft.slots=2;draft.loop=1;
  for(unsigned i=0;i<2;i++) {
    draft.length[i]=P05_QUARTER*2;
    draft.order[i]=i;
    if (note(1+i*4,i,0,50+5*i)||note(2+i*4,i,3,57+5*i)||note(3+i*4,i,6,60+5*i))
      return -2;
    /* Intentionally insert the scene after its note. */
    l04_row scene={0,4+i*4,{0,(int)i+1,1,P06_SCENE},i};
    if (l04_put(&draft,scene,0)) return -3;
  }
  if (l04_submit(&ed,&draft,0)) return -4;
  for(unsigned i=0;i<3;i++) l04_step(&ed,&work);
  return l04_apply(&ed,&clock.next);
}

int edit(unsigned mode) {
  const l04_bank *b=l04_current(&ed);
  if (!b || mode>3) return L04_INVALID;
  draft=b->score;
  if (mode==1) {
    l04_row r=draft.row[0];
    r.cue.value^=0x0c00; /* D3 (50) ↔ D4 (62) */
    if (l04_put(&draft,r,1)) return L04_INVALID;
  } else if (mode==2) {
    draft.order[0]^=1; draft.order[1]^=1;
  } else if (mode==3) {
    /* Synthetic routed pad, 17 frames behind the fourth sixteenth. */
    const uint64_t f=24017;
    fw_midi hit={153,38,116};
    int rc=draft.count==8 ? l04_record(&draft,9,f,0,24017*120,2,hit) : l04_remove(&draft,9);
    if (rc) return rc;
  }
  return l04_submit(&ed,mode?&draft:0,clock.next.block.first);
}
int slice(void) {return l04_step(&ed,&work);}
unsigned revision(void) {return l04_current(&ed)->window.revision;}
unsigned undoable(void) {return ed.parent!=L04_NONE;}
int field(unsigned i,unsigned j) {return i<32 && j<5 ? rows[i][j] : -1;}
int render(void) {
  unsigned n=0;
  int rc=l04_apply(&ed,&clock.next);
  if (rc!=L04_EMPTY && rc!=L04_OK && rc!=L04_BUSY) return -1;
  const p06_window *w=&l04_current(&ed)->window;
  for(unsigned i=0;i<3000;i++) {
    frame_tick t;
    p05_event start={0,0,P05_START};
    if (!frame_next(&clock,&t) || p05_block(&song,&t,&start,!t.block.first,&view) ||
        p06_play(w,&view,0,&batch)) return -2;
    for(unsigned j=0;j<batch.count;j++) {
      if (n==32) return -3;
      const p06_event *e=&batch.event[j];
      int *r=rows[n++];
      r[0]=(int)(i*32+e->offset);r[1]=e->cue.tick;
      r[2]=e->cue.kind;r[3]=e->cue.target;r[4]=e->cue.value;
    }
  }
  return (int)n;
}
#ifdef __wasm__
/* Standalone WASM has no libc. */
#include <stddef.h>
void *memcpy(void *dst,const void *src,size_t n) {
  unsigned char *a=dst;
  const unsigned char *b=src;
  for(size_t i=0;i<n;i++) a[i]=b[i];
  return dst;
}
#endif
