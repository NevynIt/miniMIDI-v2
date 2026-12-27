#include "player.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int replay(unsigned);
int field(unsigned,unsigned);
static frame_source clock;
static p05_state song;
static p05_view view;
static p06_batch b;
static void block(const p05_event *in,unsigned n) {
  frame_tick t;
  assert(frame_next(&clock,&t));
  assert(p05_block(&song,&t,in,n,&view)==P05_OK);
}
static void reset(unsigned hz) {
  assert(frame_start(&clock,73,0,hz));
  assert(!p05_init(&song,&clock.next));
}
int main(void) {
  fprintf(stderr,"bytes window=%zu batch=%zu cue=%zu event=%zu\n",
          sizeof(p06_window),sizeof b,sizeof(p06_cue),sizeof(p06_event));
  reset(48000);
  p05_event start={0,0,P05_START};
  block(&start,1);
  _Alignas(64) mm_cell pool[2];
  mm_arena arena;
  mm_track track;
  mm_write writer={0};
  assert(mm_init(&arena,pool,2) && mm_bind(&arena,&track,2,0,0));
  assert(mm_writer(&track,&writer));
  mm_write busy={0};
  assert(!mm_writer(&track,&busy));
  int16_t *click=mm_output(&writer,0);
  p06_window w={1,42,45000,1,0,{{0}}};
  assert(p06_play(&w,&view,&writer,&b)==P06_EMPTY && !b.count && click[0]==12000);
  click[0]=123;
  assert(p06_play(NULL,&view,&writer,&b)==P06_INVALID);
  w.count=33;
  assert(p06_play(&w,&view,&writer,&b)==P06_INVALID);
  w.count=32;
  for (int i=0;i<32;i++) w.cue[i]=(p06_cue){0,i,1,P06_PARAMETER};
  p06_window saved=w;
  assert(!p06_play(&w,&view,&writer,&b) && b.count==32 && b.revision==42);
  for(int i=0;i<32;i++) assert(!b.event[i].offset && b.event[i].cue.value==i);
  assert(!memcmp(&saved,&w,sizeof w));
  w.cue[0].kind=P06_MIDI;
  assert(p06_play(&w,&view,&writer,&b)==P06_INVALID);
  w.cue[0]=(p06_cue){0,P06_MIDI_WORD(144,60,90),0,P06_MIDI};
  assert(p06_play(&w,&view,&writer,&b)==P06_INVALID); /* tie order */
  w=saved;
  w.cue[31].tick=w.length;
  assert(p06_play(&w,&view,&writer,&b)==P06_INVALID);
  w=saved;
  reset(48000);
  block((p05_event[]){{0,0,P05_START},{0,1,P05_SEEK}},2);
  click[0]=123;
  assert(p06_play(&w,&view,&writer,&b)==P06_FULL && !b.count && click[0]==123);
  w.count=16;
  assert(!p06_play(&w,&view,&writer,&b) && b.count==32 && b.event[16].offset==1);
  block(NULL,0);
  assert(p06_play(&w,&view,&writer,&b)==P06_TRACK);
  mm_publish(&writer);
  assert(p06_play(&w,&view,&writer,&b)==P06_TRACK);
  view.at[31].denominator=0;
  assert(p06_play(&w,&view,NULL,&b)==P06_INVALID && !b.count);
  reset(48000);
  w.count=3;
  w.cue[0].tick=0;w.cue[1].tick=3720;w.cue[2].tick=3840;
  block(&start,1);
  assert(!p06_play(&w,&view,NULL,&b) && b.count==2 && b.event[1].offset==31);
  p06_batch handed=b;
  block((p05_event[]){{0,0,P05_STOP},{0,8,P05_CONTINUE}},2);
  assert(!p06_play(&w,&view,NULL,&b) && b.count==1 && b.event[0].offset==8);
  assert(handed.count==2 && handed.event[1].cue.tick==3720);
  block((p05_event[]){{3721,3,P05_SEEK},{3720,4,P05_SEEK},{3720,5,P05_SEEK}},3);
  assert(!p06_play(&w,&view,NULL,&b) && b.count==3 &&
         b.event[0].offset==4 && b.event[1].offset==5 && b.event[2].offset==6);
  w.count=2;w.cue[1].tick=44999;
  block((p05_event[]){{44998,0,P05_SEEK}},1);
  assert(!p06_play(&w,&view,NULL,&b) && b.count==2 && b.event[0].offset==1 &&
         b.event[0].cue.tick==44999 && b.event[1].cue.tick==0 && b.cursor==3718);
  w.loop=0;
  assert(!p06_play(&w,&view,NULL,&b) && b.count==1 && b.cursor==45000);
  reset(44100);
  block((p05_event[]){{0,0,P05_START},{123456,0,P05_TEMPO}},2);
  w.cue[1].tick=4000;
  assert(!p06_play(&w,&view,NULL,&b) && b.event[1].offset==30);
  /* R47: the prepared Halo scene changes only at bar 5 during loss. */
  reset(48000);
  w=(p06_window){1,47,32*P05_QUARTER,0,1,{{16*P05_QUARTER,1,0,P06_SCENE}}};
  unsigned launches=0;
  for(unsigned f=0;f<=373440;f+=32) {
    p05_event e[3]={{125000,0,P05_TEMPO},{0,0,P05_START}};
    unsigned n=f?0:2;
    if(f<359040 && f%960==0) e[n++]=(p05_event){0,0,P05_PULSE};
    block(e,n);
    assert(!p06_play(&w,&view,NULL,&b));
    if(b.count) {
      assert(b.count==1 && f==368640 && !b.event[0].offset && view.at[0].sync==P05_FREE);
      ++launches;
    }
  }
  assert(launches==1);
  fprintf(stderr,"PASS R47 scene once at 368640 during freewheel\n");
  puts("case,frame,tick,kind,target,value");
  for(int m=0;m<4;m++) {
    int n=replay(m);
    assert(n>0);
    for(int i=0;i<n;i++) printf("%d,%d,%d,%d,%d,%d\n",m,field(i,0),field(i,1),
                               field(i,2),field(i,3),field(i,4));
  }
}
