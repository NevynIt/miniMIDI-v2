#include "transport.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <inttypes.h>

static frame_source source;
static p05_state s;
static p05_view v;
static void init(unsigned rate, uint64_t first) {
  assert(frame_start(&source,9,first,rate));
  assert(p05_init(&s,&source.next)==P05_OK);
}
static void play(const p05_event *e, unsigned n) {
  frame_tick t;
  assert(frame_next(&source,&t));
  assert(!p05_block(&s,&t,e,n,&v));
}
static void reject(frame_tick t, const p05_event *e, unsigned n, int code) {
  p05_state old;
  p05_view prior;
  memcpy(&old,&s,sizeof s);
  memcpy(&prior,&v,sizeof v);
  assert(p05_block(&s,&t,e,n,&v)==code);
  assert(!memcmp(&s,&old,sizeof s) && !memcmp(&v,&prior,sizeof v));
}
static void row(unsigned k) {
  p05_score x = p05_position(&v,k);
  printf("%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%u,%u,%u,%u\n",
    v.time.block.first+k,x.tick,x.bar,x.beat,v.at[k].speed,v.at[k].sync,v.at[k].running);
}

int main(void) {
  fprintf(stderr,"state %zu view %zu event %zu bytes\n",sizeof s,sizeof v,sizeof(p05_event));
  puts("frame,tick,bar0,beat0,milliBPM,sync,running");
  init(48000,0);
  p05_event edges[]={{0,0,P05_START},{0,8,P05_STOP},{0,12,P05_CONTINUE},
    {3*256+8,15,P05_METER},{8*4*P05_QUARTER,16,P05_SEEK},
    {0,20,P05_STOP},{5,21,P05_SPP},{0,31,P05_CONTINUE}};
  reject(source.next,edges,9,P05_FULL);
  reject(source.next,(p05_event[]){{0,6,P05_START},{0,5,P05_STOP}},2,P05_INVALID);
  reject(source.next,(p05_event[]){{0,32,P05_STOP}},1,P05_INVALID);
  reject(source.next,(p05_event[]){{259,0,P05_METER}},1,P05_INVALID);
  reject(source.next,(p05_event[]){{300001,0,P05_TEMPO}},1,P05_INVALID);
  frame_tick bad = source.next;
  ++bad.epoch;
  reject(bad,edges,8,P05_CLOCK);
  play(edges,8);
  reject(v.time,edges,8,P05_CLOCK);
  assert(p05_due(&v,0,0) && !p05_due(&v,8,960) && p05_due(&v,12,960));
  assert(!p05_due(&v,16,P05_QUARTER) && p05_due(&v,16,32*P05_QUARTER));
  assert(!p05_due(&v,17,32*P05_QUARTER) && p05_due(&v,31,5*P05_QUARTER/4));
  row(0);row(8);row(12);row(16);row(31);
  play((p05_event[]){{0,0,P05_REWIND},{0,1,P05_CONTINUE},{0,1,P05_STOP},
    {0,3,P05_START},{720000,5,P05_SEEK},{720000,6,P05_SEEK}},6);
  assert(!v.at[1].running && !v.at[1].phase && p05_due(&v,3,0));
  assert(p05_due(&v,5,720000) && p05_due(&v,6,720000));
  for (unsigned hz=44100; hz<=48000; hz+=3900) {
    uint64_t base = UINT64_C(4294967264);
    init(hz,base);
    p05_event start[]={{123456,7,P05_TEMPO},{0,7,P05_START}};
    for (unsigned b=0;b<30000;b++) {
      play(start,b?0:2);
      for (unsigned k=0;k<32;k++) {
        unsigned f = b*32+k;
        uint64_t want = f<7 ? 0 : (uint64_t)(f-7)*123456*48;
        assert(v.time.block.first+k == base+f && v.time.epoch==9);
        assert(v.at[k].phase==want && p05_position(&v,k).tick == want/hz);
        assert(p05_due(&v,k,P05_QUARTER)==(f==7+(UINT64_C(60000)*hz+123455)/123456));
      }
    }
    row(31);
  }
  /* R47 NIGHT 8 clock projection. External return is a tempo observation. */
  init(48000,0);
  for(unsigned f=0; f<=416640; f+=32) {
    p05_event e[4]; unsigned n=0;
    if (!f) {
      e[n++]=(p05_event){125000,0,P05_TEMPO};
      e[n++]=(p05_event){0,0,P05_START};
    }
    for(unsigned k=0;k<32;k++) {
      unsigned a=f+k;
      if ((a<359040 && !(a%960)) || (a>=373440 && a<416640 && !((a-373440)%1200)))
        e[n++]=(p05_event){0,k,P05_PULSE};
    }
    play(e,n);
    if(f==5760||f==359040||f==365280||f==368640||f==380640||f==416640) row(0);
    if(f==366240) row(1);
    if(f==365280) assert(v.at[0].sync==P05_FREE);
    if(f==380640) assert(v.at[0].sync==P05_FOLLOW);
  }
  assert(p05_position(&v,0).tick==51327000);
  init(48000,0);
  for(unsigned f=0;f<=7200;f+=32) {
    unsigned off = (1200-f%1200)%1200;
    p05_event e[]={{0,off,P05_PULSE},{0,off+1,P05_PULSE}};
    play(e,off<32?2:0);
  }
  assert(!v.at[0].running && !v.at[0].phase && v.at[0].sync==P05_FOLLOW);
  s.pos.phase = UINT64_MAX;
  reject(source.next,NULL,0,P05_END);
  init(48000,0);
  play((p05_event[]){{0,0,P05_START},{0,10,P05_STOP},{0,10,P05_CONTINUE}},3);
  assert(v.at[10].running && p05_due(&v,10,1200));
  assert(!p05_due(&v,10,UINT64_MAX));
}
