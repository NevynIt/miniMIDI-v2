#include "timed.h"
#define STEP (P05_QUARTER/4u)
static p05_view view;
static int rows[256][7];
static unsigned count;
int field(unsigned r,unsigned i){return r<count && i<7 ? rows[r][i] : -1;}

static void send(mc_window *in,uint8_t *offset,unsigned k,unsigned status,unsigned a,unsigned b) {
  offset[in->count]=k;
  in->event[in->count++]=(mc_event){0,{status,a,b}};
}
/* Independent R206 source, P05 clock, no song or editor. */
_Alignas(64) static mm_cell cell;
int replay(unsigned mode,unsigned taps,unsigned transpose) {
  if(mode>6 || taps>2 || transpose>12) return -1;
  frame_source clock;
  p05_state song;
  p02_state unit;
  mm_arena arena;
  mm_track track;
  count=0;
  p02_config c={STEP,STEP/2,STEP*3/2,0,P02_ARP,mode%4,taps,{0,{144,48+transpose,94}}};
  if(mode==4) c.mode=P02_AUTO;
  if(mode==5) c.mode=P02_HIT;
  if(!frame_start(&clock,73,0,48000) || p05_init(&song,&clock.next) ||
     p02_init(&unit,&clock.next,c) || !mm_init(&arena,&cell,1) || !mm_bind(&arena,&track,1,0,0))
    return -2;
  for(unsigned f=0;f<96000;f+=32) {
    frame_tick t;
    if(!frame_next(&clock,&t))return -3;
    mc_window in;
    in.clock=t.block;in.count=0;
    uint8_t offsets[16];
    p05_event commands[3];
    unsigned n=0;
    if(mode==6 && !f) commands[n++]=(p05_event){0,0,P05_START};
    for(unsigned k=0;k<32;k++){
      unsigned a=f+k;
      if(mode<4 || mode==6){
        if(a==5 || a==48005) {
          unsigned status=a==5?144:128;
          send(&in,offsets,k,status,67+transpose,80);
          send(&in,offsets,k,status,60+transpose,96);
          send(&in,offsets,k,status,64+transpose,88);
        }
        if(mode==6 && a==12000) commands[n++]=(p05_event){90000,k,P05_TEMPO};
      } else if(mode==4) {
        if(a%1200==0)commands[n++]=(p05_event){0,k,P05_PULSE};
        if(a==64000)send(&in,offsets,k,252,0,0);
      } else {
        if(a==31) send(&in,offsets,k,144,72+transpose,108);
        if(a==32) send(&in,offsets,k,252,0,0);
      }
    }
    if(p05_block(&song,&t,commands,n,&view))return -4;
    mm_read read={0};
    if(mode==4) {
      mm_write w={0};
      if(!mm_advance(&track,f/32)||!mm_writer(&track,&w))return -5;
      int16_t *dst=mm_output(&w,0);
      for(unsigned k=0;k<32;k++) dst[k]=(int)((f+k)%24000)*2-24000;
      mm_publish(&w);
      if(!mm_reader(&track,&read)) return -6;
    }
    p02_batch out;
    int rc=p02_block(&unit,&view,in.count?&in:0,offsets,mode==4?&read:0,&out);
    if(mode==4)mm_release(&read);
    if(rc) return -7;
    for(unsigned j=0;j<out.midi.count;j++){
      if(count==256)return -8;
      unsigned off=out.offset[j];
      fw_midi m=out.midi.event[j].data;
      int *r=rows[count++];
      r[0]=f+off;r[1]=m.status;r[2]=m.a;r[3]=m.b;
      r[4]=view.at[off].speed;r[5]=view.at[off].sync;r[6]=out.high;
    }
  }
  return unit.count ? -9 : (int)count;
}
