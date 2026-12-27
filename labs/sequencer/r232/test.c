#include "tape.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int prepare(unsigned);
int process(unsigned,unsigned,unsigned,unsigned);
int turn(unsigned,unsigned,unsigned);
unsigned info(unsigned);
const p21_take *snapshot(void);
int16_t *audio(void);

static void compare(void) {
  FILE *dry=fopen("build/dry.raw","rb"), *gold=fopen("build/gold.raw","rb");
  assert(dry && gold);
  static int16_t expected[384000];
  unsigned ops[]={P21_CAPTURE,P21_DUB,P21_DUB,P21_UNDO,P21_DUB};
  unsigned ids[]={1,2,3,2,4};
  assert(!prepare(192000));
  for (unsigned i=0;i<5;i++) {
    if (ops[i]!=P21_UNDO) assert(fread(audio(),sizeof expected,1,dry)==1);
    assert(fread(expected,sizeof expected,1,gold)==1);
    assert(!turn(ops[i],i==4?5000:10000,0));
    assert(info(0)==ids[i] && !info(2) && !info(3));
    const p21_take *take=snapshot();
    assert(take && take->frames==192000 && take->rate==48000 && take->epoch==3);
    for (unsigned f=0;f<take->frames;f++) {
      assert(take->left[f/32].pcm[f%32]==expected[2*f]);
      assert(take->right[f/32].pcm[f%32]==expected[2*f+1]);
    }
    assert(!memcmp(expected,audio(),sizeof expected));
    memset(audio(),0xa5,sizeof expected);
    assert(!turn(P21_NONE,0,0));
    assert(!memcmp(expected,audio(),sizeof expected));
  }
  fclose(dry);fclose(gold);
  puts("PASS native R141 five prints/undo and five input-free replays, 3840000 sample codes");
}

static void boundaries(void) {
  int16_t *pcm=audio();
  assert(!prepare(45));
  assert(process(P21_PLAY,0,0,0)==P21_EMPTY);
  for(unsigned f=0;f<224;f+=32) {
    for (unsigned k=0;k<32;k++) {
      int a=f+k;
      int x=a<45 ? 101+2*a : a>=90 && a<135 ? 1000+a : 0;
      pcm[2*k]=x;pcm[2*k+1]=-x;
    }
    unsigned op=f==0?P21_CAPTURE:f==64?P21_DUB:f==160?P21_UNDO:P21_NONE;
    assert(!process(op,5000,f<160,0));
    for(unsigned k=0;k<32;k++) {
      unsigned a=f+k;
      int old=101+2*(a%45);
      int x=(a>=90 && a<180)?old/2+1090+(int)(a%45):old;
      assert(pcm[2*k]==x && pcm[2*k+1]==-x);
    }
    assert(info(3)==(f+32)%45);
    if(f==32) assert(info(0)==1 && info(1)==0);
    if(f==128) assert(info(0)==2 && info(1)==90 && info(5)==1);
    if(f==160) assert(info(0)==1 && info(5)==0);
  }
  assert(process(P21_UNDO,0,0,0)==P21_EMPTY);
  assert(process(P21_DUB,10001,1,0)==P21_RANGE);
  assert(info(6)==224);
  assert(process(P21_DUB,10000,0,0)==P21_STARVED);
  assert(pcm[0]==189 && pcm[1]==-189);
  for(unsigned i=2;i<64;i++) assert(!pcm[i]);
  assert(!info(4) && info(0)==1);
  assert(!process(P21_PLAY,0,0,0) && pcm[0]==101);
  puts("PASS 45-frame stereo wrap, queue at 64 → dub at 90, undo at 180, starvation at 225");
}

static void faults(void) {
  assert(!prepare(64));
  assert(process(P21_CAPTURE,0,0,0)==P21_STARVED && !info(0));
  int16_t *p=audio();
  for(unsigned i=0;i<128;i++) p[i]=i%2 ? -22000 : 22000;
  assert(!turn(P21_CAPTURE,0,0));
  assert(!turn(P21_DUB,10000,0) && info(2)==128);
  assert(p[0]==32767 && p[1]==-32768 && info(0)==3 && info(5)==2);
  assert(turn(P21_DUB,0,1)==P21_STARVED);
  assert(info(0)==3 && info(5)==2 && !info(4));
  assert(!process(P21_PLAY,0,0,0) && p[0]==32767);
  assert(!process(P21_STOP,0,0,0));
  assert(!process(P21_UNDO,0,0,0) && !info(4));
  assert(!process(P21_PLAY,0,0,0) && p[0]==22000);
  assert(!process(P21_DUB,0,1,0));
  assert(!process(P21_STOP,0,0,0));
  assert(info(0)==2 && !info(4));
  assert(!process(P21_PLAY,0,0,0));
  assert(!process(P21_DUB,0,1,0));
  assert(process(P21_UNDO,0,1,0)==P21_BUSY);
  assert(!process(P21_NONE,0,1,0));
  puts("PASS no phantom first take, signed saturation, failed third pass preserves undo, stop/discard and busy retry");
}

static void admission(void) {
  _Alignas(64) mm_cell cells[8];
  mm_arena a;
  p21_tape s;
  frame_source clock;
  assert(frame_start(&clock,9,4294967264ULL,44100));
  assert(mm_init(&a,cells,8));
  assert(p21_init(&s,&a,&clock.next,31)==P21_RANGE);
  assert(p21_init(&s,&a,&clock.next,192001)==P21_RANGE);
  assert(p21_init(&s,&a,&clock.next,33)==P21_SPACE && !a.used);
  assert(!p21_init(&s,&a,&clock.next,32) && a.used==6);
  assert(!p21_current(&s));
  frame_tick t=clock.next;
  ++t.epoch;
  assert(p21_block(&s,&t,NULL,NULL,NULL,NULL,0,0)==P21_CLOCK);
  mm_track l,r;
  mm_write x={0},y={0};
  assert(mm_bind(&a,&l,1,0,0) && mm_bind(&a,&r,1,0,0));
  assert(mm_writer(&l,&x)&&mm_writer(&r,&y));
  assert(p21_block(&s,&clock.next,NULL,NULL,&x,&y,0,0)==P21_LEASE);
  mm_publish(&x);mm_publish(&y);
  for(int i=0;i<2;i++) {
    assert(frame_next(&clock,&t));
    assert(mm_advance(&l,t.block.first/32)&&mm_advance(&r,t.block.first/32));
    assert(mm_writer(&l,&x)&&mm_writer(&r,&y));
    assert(!p21_block(&s,&t,NULL,NULL,&x,&y,0,0));
    mm_publish(&x);mm_publish(&y);
  }
  assert(s.next==4294967328ULL);
  printf("PASS quotas and leases, 44.1 kHz 32-bit crossing, host state %zu B\n",sizeof s);
}
int main(void) {
  compare(); boundaries(); faults(); admission();
}
