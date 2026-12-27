#include "edit.h"
#include <assert.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

static l04_editor ed;
static l04_worker work;
static l04_score draft;
static frame_source clock_source;
static p05_state song;
static p05_view view;
static p06_batch out;
_Alignas(64) static mm_cell pool[AQ_DEPTH];

static int complete(void) {
  for (int i=0;i<97;i++) {
    int r=l04_step(&ed,&work);
    if (r!=L04_MORE) return r;
  }
  assert(0);
  return -1;
}

static void memory(const char *file) {
  FILE *in=fopen(file,"r");
  char header[100];
  assert(in && fgets(header,sizeof header,in));
  fputs(header,stdout);
  for(unsigned i=0;i<8;i++) draft.length[i]=4*P05_QUARTER;
  draft.loop=draft.slots=1;
  unsigned f,id,src,status,a,b;
  while (fscanf(in,"%u,%u,%u,%u,%u,%u",&f,&id,&src,&status,&a,&b)==6) {
    assert(!l04_record(&draft,id,f,f/92160,(f%92160)*125,src,(fw_midi){status,a,b}));
  }
  assert(draft.count==68 && feof(in));fclose(in);
  unsigned row=0;
  for(unsigned bar=0;bar<8;bar++) {
    draft.order[0]=bar;
    assert(!l04_submit(&ed,&draft,clock_source.next.block.first));
    assert(!complete() && !l04_apply(&ed,&clock_source.next));
    const l04_bank *bank=l04_current(&ed);
    for(unsigned i=0;i<2880;i++) {
      frame_tick t;
      p05_event start[]={{125000,0,P05_TEMPO},{0,0,P05_START}};
      assert(frame_next(&clock_source,&t));
      assert(!p05_block(&song,&t,start,t.block.first?0:2,&view));
      assert(!p06_play(&bank->window,&view,NULL,&out));
      for(unsigned j=0;j<out.count;j++) {
        const p06_event *x=&out.event[j];
        l04_row r;
        assert(!l04_export(&bank->score,row++,&r));
        assert(r.frame==t.block.first+x->offset && r.pattern==bar);
        assert(x->cue.tick==r.cue.tick && x->cue.target==r.cue.target &&
               x->cue.value==r.cue.value && x->cue.kind==P06_MIDI);
        unsigned m=x->cue.value;
        printf("%" PRIu64 ",%u,%u,%u,%u,%u\n",r.frame,r.id,x->cue.target,m>>16,(m>>8)&255,m&255);
      }
    }
  }
  assert(row==68);
}

static void *prepare(void *unused) {
  (void)unused;
  assert(complete()==L04_OK);
  return NULL;
}
static void handoff(void) {
  frame_tick t=clock_source.next;
  const l04_bank *old=l04_current(&ed);
  p06_window before=old->window;
  draft.order[0]=0;
  assert(!l04_submit(&ed,&draft,t.block.first+32));
  assert(l04_submit(&ed,&draft,0)==L04_BUSY);
  assert(l04_step(&ed,&work)==L04_MORE);
  assert(l04_apply(&ed,&t)==L04_BUSY);
  draft.row[0].cue.value=0; /* caller edits its copy immediately */
  pthread_t worker;
  assert(!pthread_create(&worker,NULL,prepare,NULL));
  for (unsigned j=0;j<1000;j++) {
    assert(!p06_play(&old->window,&view,NULL,&out));
    assert(out.revision==before.revision && !memcmp(&before,&old->window,sizeof before));
  }
  assert(!pthread_join(worker,NULL));
  assert(l04_apply(&ed,&t)==L04_EARLY);
  assert(l04_current(&ed)==old);
  ++t.epoch;
  assert(l04_apply(&ed,&t)==L04_INVALID);
  --t.epoch;
  t.block.first+=32;
  assert(!l04_apply(&ed,&t));
  assert(l04_current(&ed)->window.cue[0].value==P06_MIDI_WORD(144,62,97));
  assert(!l04_submit(&ed,NULL,0) && !complete() && !l04_apply(&ed,&t));
  const l04_bank *restored=l04_current(&ed);
  assert(restored->window.revision==before.revision+2);
  assert(!memcmp(&restored->score,&old->score,sizeof draft));
  assert(l04_submit(&ed,NULL,0)==L04_EMPTY);
  draft=restored->score;
  assert(!l04_submit(&ed,&draft,0) && l04_step(&ed,&work)==L04_MORE);
  assert(!l04_cancel(&ed) && complete()==L04_CANCELLED);
  assert(l04_apply(&ed,&t)==L04_CANCELLED);
  draft.slots=8;
  for(unsigned j=0;j<8;j++) draft.order[j]=j;
  assert(!l04_submit(&ed,&draft,0) && complete()==L04_FULL);
  assert(l04_apply(&ed,&t)==L04_FAILED && l04_current(&ed)==restored);
  draft.row[1].id=draft.row[0].id;
  assert(!l04_submit(&ed,&draft,0) && complete()==L04_INVALID);
  assert(l04_apply(&ed,&t)==L04_FAILED && l04_current(&ed)==restored);
}

static void ties(void) {
  draft.count=0; draft.slots=2;draft.order[1]=0;
  int values[]={P06_MIDI_WORD(192,42,0),P06_MIDI_WORD(176,74,96),
                P06_MIDI_WORD(144,72,108),-8000,1,21,11,2};
  for(unsigned i=0;i<8;i++) {
    l04_row r={0,i+1,{0,values[i],1,i<3?P06_MIDI:7-i},0};
    assert(!l04_put(&draft,r,0));
    assert(l04_put(&draft,r,0)==L04_INVALID);
  }
  assert(!l04_submit(&ed,&draft,0) && !complete() && !l04_apply(&ed,&clock_source.next));
  const p06_window *w=&l04_current(&ed)->window;
  assert(w->count==16);
  unsigned order[]={7,6,5,4,3,0,1,2};
  for(unsigned i=0;i<16;i++)
    assert(w->cue[i].tick==(i/8)*4*P05_QUARTER && w->cue[i].value==values[order[i%8]]);
  assert(!l04_remove(&draft,1) && l04_remove(&draft,1)==L04_EMPTY);
  for(unsigned i=7;i<96;i++)
    assert(!l04_record(&draft,i+10,UINT64_MAX-i,2,i,3,(fw_midi){128,40,78}));
  assert(l04_record(&draft,120,0,2,0,0,(fw_midi){144,48,0})==L04_FULL);
  l04_row r;
  assert(!l04_export(&draft,95,&r) && r.frame==UINT64_MAX-95);
  assert(l04_export(&draft,96,&r)==L04_INVALID);
  draft.slots=8;
  for(unsigned i=0;i<8;i++)draft.order[i]=7;
  assert(!l04_submit(&ed,&draft,0));
  for(unsigned i=0;i<96;i++) assert(l04_step(&ed,&work)==L04_MORE);
  assert(!l04_step(&ed,&work) && !l04_apply(&ed,&clock_source.next));
  assert(!l04_current(&ed)->window.count);
}
int main(int argc,char **argv) {
  mm_arena arena;
  assert(argc==2 && mm_init(&arena,pool,AQ_DEPTH));
  assert(!l04_init(&ed,&arena,7) && !l04_current(&ed));
  assert(frame_start(&clock_source,7,0,48000) && !p05_init(&song,&clock_source.next));
  memory(argv[1]);handoff();ties();
  fprintf(stderr,"PASS 68 exact R92 events, 1000 concurrent reads, due/undo, cancel, overflow, R04 ties and 97-call bound. Host bytes editor=%zu worker=%zu score=%zu\n",sizeof ed,sizeof work,sizeof draft);
}
