#include "transport.h"
/* Real R206 + P05, one owner. UI drives synthetic System commands. */
static frame_source source;
static p05_state song;
static p05_view view;
int reset(uint32_t rate) {
  return frame_start(&source, 7, 0, rate) && p05_init(&song,&source.next)==P05_OK;
}
int run(unsigned blocks, unsigned op, uint64_t value, unsigned offset) {
  if (!blocks || blocks > 16000 || offset >= 32 || op > 255) return 0;
  p05_event event = {value,offset,op};
  for (unsigned i=0; i<blocks; ++i) {
    frame_tick t = source.next;
    if (p05_block(&song,&t,&event,!i && op!=255,&view)) return 0;
    if (!frame_next(&source,&t)) return 0;
  }
  return 1;
}
uint64_t field(unsigned k, unsigned id) {
  if (k>=32) return 0;
  p05_score score = p05_position(&view,k);
  switch (id) {
  case 0: return view.time.block.first+k;
  case 1: return score.tick;
  case 2: return score.bar;
  case 3: return score.beat;
  case 4: return view.at[k].speed;
  case 5: return view.at[k].sync;
  case 6: return view.at[k].running;
  default: return score.within;
  }
}
/* One selected MIDI System source. Periodic messages may land mid-block. */
int night(unsigned through) {
  if (through>416640 || !reset(48000)) return 0;
  while (source.next.block.first <= through) {
    unsigned f=(unsigned)source.next.block.first;
    p05_event e[3];
    e[0]=(p05_event){125000,0,P05_TEMPO};
    e[1]=(p05_event){0,0,P05_START};
    unsigned n=f?0:2;
    unsigned next = f<359040 ? (f+959)/960*960 :
                    f<373440 ? 373440 : 373440+(f-373440+1199)/1200*1200;
    if (next<f+32 && (next<359040 || (next>=373440 && next<416640)))
      e[n++]=(p05_event){0,next-f,P05_PULSE};
    frame_tick t;
    if (!frame_next(&source,&t) || p05_block(&song,&t,e,n,&view)) return 0;
  }
  return 1;
}
