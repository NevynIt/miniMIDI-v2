#include "tape.h"
/* Host only. Rehearsal supplies rendered stereo samples. Provider sees leases only. */
#define MAX P21_MAX_FRAMES
_Alignas(64) static mm_cell pool[6*(MAX/32)+8];
static mm_track ports[4];
static frame_source source;
static p21_tape tape;
static int16_t pcm[2*MAX];
const p21_take *snapshot(void) {return p21_current(&tape);}
int16_t *audio(void) { return pcm; }
int prepare(unsigned frames) {
  mm_arena a;
  if (!frame_start(&source,3,0,48000) || !mm_init(&a,pool,6*(MAX/32)+8)) return -1;
  for(unsigned i=0;i<4;i++) if (!mm_bind(&a,&ports[i],2,0,0)) return -2;
  return p21_init(&tape,&a,&source.next,frames);
}
unsigned info(unsigned id) {
  const p21_take *take=p21_current(&tape);
  switch (id) {
  case 0: return take?take->id:0;
  case 1: return take?take->first:0;
  case 2: return take?take->clips:0;
  case 3: return tape.head;
  case 4: return tape.running;
  case 5: return tape.parent<3?tape.bank[tape.parent].id:0;
  default: return source.next.block.first;
  }
}
int process(unsigned command,unsigned gain,unsigned dry,unsigned at) {
  if (at>MAX-32) return -1;
  frame_tick t=source.next;
  for(unsigned i=0;i<4;i++) if(!mm_advance(&ports[i],t.block.first>>5)) return -2;
  mm_read l={0},r={0};
  mm_write a={0},b={0};
  if (dry) {
    for(unsigned ch=0;ch<2;ch++) {
      if(!mm_writer(&ports[ch],&a)) return -3;
      int16_t *p=mm_output(&a,0);
      for(unsigned j=0;j<32;j++) p[j]=pcm[2*(at+j)+ch];
      mm_publish(&a);
    }
    if (!mm_reader(&ports[0],&l)||!mm_reader(&ports[1],&r)) return -4;
  }
  if (!mm_writer(&ports[2],&a)||!mm_writer(&ports[3],&b)) return -5;
  int rc=p21_block(&tape,&t,dry?&l:0,dry?&r:0,&a,&b,command,gain);
  if (dry) { mm_release(&l); mm_release(&r); }
  mm_publish(&a); mm_publish(&b);
  if (rc && rc!=P21_STARVED) return rc;
  if(!frame_next(&source,&t)) return -6;
  for(unsigned ch=0;ch<2;ch++) {
    if(!mm_reader(&ports[2+ch],&l)) return -7;
    const int16_t *p=mm_input(&l,0);
    for(unsigned j=0;j<32;j++) pcm[2*(at+j)+ch]=p[j];
    mm_release(&l);
  }
  return rc;
}
/* Aligned browser passes. For nonaligned boundary tests use process directly. */
int turn(unsigned op,unsigned gain,unsigned drop) {
  if (tape.frames%32 || !tape.frames) return -8;
  for(unsigned i=0;i<tape.frames;i+=32) {
    int dry=(op==P21_CAPTURE || op==P21_DUB) && (!drop || i!=(tape.frames/64)*32);
    int rc=process(i?0:op,gain,dry,i);
    if(rc) return rc;
  }
  return 0;
}
