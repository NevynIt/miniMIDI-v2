#include "timed.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int replay(unsigned,unsigned,unsigned);
int field(unsigned,unsigned);

static frame_source clock;
static p05_state song;
static p05_view view;
static p02_state unit;
static p02_batch out;
static mc_window in;
static uint8_t offset[16];
static void setup(p02_config c,uint64_t start,unsigned hz) {
  assert(frame_start(&clock,73,start,hz) && !p05_init(&song,&clock.next));
  assert(p02_init(&unit,&clock.next,c)==P02_OK);
}
static void tick(p05_event *events,unsigned n) {
  frame_tick t;
  assert(frame_next(&clock,&t) && !p05_block(&song,&t,events,n,&view));
  in.clock=t.block;in.count=0;
}
static void send(unsigned off,unsigned status,unsigned a,unsigned b) {
  offset[in.count]=off;
  in.event[in.count++]=(mc_event){3,{status,a,b}};
}
static int run(void) {
  return p02_block(&unit,&view,&in,offset,NULL,&out);
}
static void burst(void) {
  p02_config c={64,64,32,1,P02_HIT,P02_UP,0,{0,{0,0,0}}};
  setup(c,4294967264ULL,44100);
  tick(NULL,0);
  for(unsigned j=0;j<16;j++) send(j*2,146,50+j,110);
  offset[15]=0;
  assert(run()==P02_INVALID && !unit.count);
  offset[15]=30;
  assert(!run() && out.midi.count==16 && unit.count==P02_CAP);
  assert(run()==P02_CLOCK);
  tick(NULL,0);
  send(0,146,91,99);
  assert(run()==P02_LIMIT && out.refused==1 && !out.midi.count);
  tick(NULL,0);
  assert(!run() && out.midi.count==16 && !unit.count);
  for(unsigned i=0;i<16;i++) {
    mc_event e=out.midi.event[i];
    assert(out.offset[i]==i*2 && e.cable==3 && e.data.status==130 &&
           e.data.a==50+i && !e.data.b);
  }
  assert(out.midi.clock.first==4294967328ULL);
  mc_link link={0};
  mc_session session={1,1};
  mc_reset(&link,session);
  assert(mc_put_midi(&link,session,MC_TX,&out.midi)==MC_OK);
  mc_window check;
  assert(mc_get_midi(&link,session,MC_TX,&check)==MC_OK);
  assert(check.count==16 && !memcmp(check.event,out.midi.event,sizeof check.event));
  c.taps=2;
  setup(c,0,48000);
  tick(NULL,0);
  for(unsigned i=0;i<4;i++)send(0,144,70+i,90);
  assert(run()==P02_LIMIT && out.refused==1 && out.midi.count==3 && unit.count==15);
  unsigned on=3,off=0;
  for(unsigned b=0;b<5;b++) {
    tick(NULL,0); assert(!run());
    for(unsigned i=0;i<out.midi.count;i++) {
      fw_midi m=out.midi.event[i].data;
      assert(m.a!=73);
      if (m.status==144) ++on; else ++off;
    }
  }
  assert(on==9 && off==9 && !unit.count);
  c.mode=P02_ARP;
  setup(c,0,48000);
  tick(NULL,0);
  for(unsigned i=0;i<16;i++)send(0,144,40+i,90);
  assert(!run() && unit.held==16);
  tick(NULL,0);send(0,144,90,90);
  assert(run()==P02_LIMIT && unit.held==16);
  tick(NULL,0);send(0,144,40,0);send(0,144,90,90);
  assert(!run() && unit.held==16 && out.midi.event[out.midi.count-1].data.a==42);
  c.gate=31;
  assert(p02_init(&unit,&clock.next,c)==P02_INVALID);
}
static void restart(void) {
  p02_config c={64,32,32,1,P02_HIT,0,0,{0,{0,0,0}}};
  setup(c,0,48000);
  tick(NULL,0);
  send(3,144,61,80); send(3,252,0,0); send(4,144,62,81);
  assert(!run() && out.midi.count==1 && out.offset[0]==4 && out.midi.event[0].data.a==62);
  tick(NULL,0);
  assert(!run() && out.midi.count==1 && !unit.count);
}
static void spill(void) {
  /* R04 E5 gate and echo, through a seek followed by Stop. */
  p02_config c={720000,2160000,2160000,0,P02_HIT,P02_UP,1,{0,{0,0,0}}};
  setup(c,84000,48000);
  const unsigned expect[][3]={{84000,149,80},{102000,133,0},{102000,149,53},{120000,133,0}};
  unsigned count=0;
  for(unsigned f=84000;f<=120000;f+=32) {
    p05_event msg[]={ {0,0,P05_START} };
    if(f==96000)msg[0]=(p05_event){92160000,0,P05_SEEK};
    if(f==96032)msg[0]=(p05_event){0,0,P05_STOP};
    tick(msg,f==84000||f==96000||f==96032);
    if(f==84000)send(0,149,76,80);
    if(f==96032)send(0,149,77,80);
    assert(!run());
    for(unsigned i=0;i<out.midi.count;i++){
      fw_midi m=out.midi.event[i].data;
      assert(count<4 && f+out.offset[i]==expect[count][0] &&
             m.status==expect[count][1] && m.a==76 && m.b==expect[count][2]);
      count++;
    }
  }
  assert(count==4 && !unit.count);
}
int main(void) {
  burst(); restart(); spill();
  fprintf(stderr,"PASS capacity 16 + refusal, complete pairs, 44.1k rollover, R209 transfer, R04 seek/Stop spill; state=%zu batch=%zu\n",sizeof unit,sizeof out);
  puts("mode,frame,status,key,value");
  for(int mode=0;mode<7;mode++) {
    int n=replay(mode,mode==5?2:0,0);
    assert(n>0);
    for(int i=0;i<n;i++)
      printf("%d,%d,%d,%d,%d\n",mode,field(i,0),field(i,1),field(i,2),field(i,3));
  }
}
