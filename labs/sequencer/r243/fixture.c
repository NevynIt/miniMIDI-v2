#include "player.h"
/* Host demonstration only. Night shift bass, then a reversed reply.
   Glasshouse is a projection of R04, with tempo applied by P05. */
#define Q P05_QUARTER
#define B (4*Q)
#define S (Q/4)
#define ON(t,k) {t,P06_MIDI_WORD(144,k,96),0,P06_MIDI}
#define ACT(t,kind,x) {t,x,1,P06_##kind}
static const p06_window night={1,47,2*B,1,16,{
  ACT(0,SCENE,1), ACT(0,INSTRUMENT,10), ON(0,50), ON(3*S,57), ON(6*S,60),
  ACT(8*S,INSTRUMENT,11), ACT(8*S,PARAMETER,7000), ON(10*S,65), ON(12*S,62),
  ACT(B,SCENE,2), ON(B+3*S,67), ON(B+5*S,70), ON(B+9*S,65),
  ON(B+12*S,62), ACT(B+15*S,PARAMETER,0), ON(B+15*S,55)
}};
#define C (3*B)
#define PAN(i) ACT(C+i*Q/2,PARAMETER,-8000+i*2000)
static const p06_window glass={1,4,12*B,1,26,{
  ACT(0,INSTRUMENT,10),ACT(0,EFFECT,20),ACT(0,ROUTE,0),ACT(0,PARAMETER,0),
  {0,P06_MIDI_WORD(192,7,0),0,P06_MIDI},{0,P06_MIDI_WORD(176,74,28),0,P06_MIDI},
  {0,P06_MIDI_WORD(144,50,84),0,P06_MIDI},{2*B,P06_MIDI_WORD(128,50,0),0,P06_MIDI},
  ACT(C,INSTRUMENT,11), ACT(C,EFFECT,21), ACT(C,ROUTE,1), PAN(0),
  {C,P06_MIDI_WORD(192,42,0),0,P06_MIDI},{C,P06_MIDI_WORD(176,74,96),0,P06_MIDI},
  {C,P06_MIDI_WORD(144,72,108),0,P06_MIDI},{C+12345,3500,2,P06_PARAMETER},
  PAN(1),PAN(2),PAN(3),PAN(4),PAN(5),PAN(6),PAN(7),PAN(8),
  {8*B,P06_MIDI_WORD(144,69,112),0,P06_MIDI},
  {8*B+2*S,P06_MIDI_WORD(128,69,0),0,P06_MIDI}
}};

/* CSV columns: absolute frame, loop tick, kind (6 = click), target, value. */
static int rows[160][5];
static unsigned count;
int field(unsigned r,unsigned i) {return r<count && i<5 ? rows[r][i] : 0;}
static int append(int frame,int tick,int kind,int target,int value) {
  if (count==160) return 0;
  int *r=rows[count++];
  r[0]=frame; r[1]=tick; r[2]=kind; r[3]=target; r[4]=value;
  return 1;
}
_Alignas(64) static mm_cell pool[4];
static p05_view view;
static p06_batch batch;
int replay(unsigned mode) {
  frame_source clock;
  mm_arena arena;
  mm_track track;
  p05_state song;
  count=0;
  if (mode>3 || !mm_init(&arena,pool,4) || !mm_bind(&arena,&track,4,0,0) ||
      !frame_start(&clock,73,0,48000) || p05_init(&song,&clock.next)) return -1;
  const p06_window *w=mode>=2?&glass:&night;
  unsigned limit=mode==2?921600:mode==3?144000:204000;
  for (unsigned f=0;f<limit;f+=32) {
    frame_tick t;
    p05_event event={0,0,P05_START};
    int n=!f;
    if (mode==1 && f==24000) {event=(p05_event){B,0,P05_SEEK};n=1;}
    if (mode==2 && f==288000) {event=(p05_event){100000,0,P05_TEMPO};n=1;}
    if (mode==3 && f==96000) {event=(p05_event){8*B,0,P05_SEEK};n=1;}
    if (!frame_next(&clock,&t) || p05_block(&song,&t,&event,n,&view) ||
        !mm_advance(&track,t.block.first>>5)) return -2;
    mm_write a={0};
    if (!mm_writer(&track,&a)) return -3;
    int rc=p06_play(w,&view,&a,&batch);
    mm_publish(&a);
    if (rc) return -4;
    mm_read r={0};
    if (!mm_reader(&track,&r)) return -5;
    const int16_t *pcm=mm_input(&r,0);
    unsigned i=0;
    for (unsigned k=0;k<32;k++) {
      if (pcm[k] && !append(f+k,p05_position(&view,k).tick%w->length,6,0,pcm[k])) return -6;
      while (i<batch.count && batch.event[i].offset==k) {
        const p06_cue *c=&batch.event[i++].cue;
        if (!append(f+k,c->tick,c->kind,c->target,c->value)) return -7;
      }
    }
    mm_release(&r);
    if (i!=batch.count) return -8;
  }
  return count;
}
