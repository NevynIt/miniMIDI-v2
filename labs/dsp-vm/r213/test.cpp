#include "fixture.h"
#include "voice.hpp"
#include <cassert>
#include <cstdio>
#undef assert
#define assert(x) do { if(!(x)) __builtin_trap(); } while(0)
static Voice213 state;
static unsigned count;
static uint32_t identity(void*,uint32_t x){return x;}
static uint32_t observe(void*,const fw_clock*){return ++count;}
extern "C" int32_t* replay(){
 static int32_t values[128];
 fw_fixture f{1,48000,0,4,2,{{0,{144,60,90}},{64,{128,60,0}}}};
 fw_entries table{1,pulse213,observe,identity};
 fw_row rows[4];
 count=0;
 init213(&state);
 // Capture each returned block before the runner reuses the buffer.
 for(unsigned i=0;i<4;i++){
   fw_fixture one=f;
   one.first=i*32;
   one.blocks=1;
   one.count=(i%2==0);
   one.input[0]=f.input[i/2];
   assert(fw_run(&table,&state,&one,rows)==FW_OK);
   assert(rows[0].pb==32 && rows[0].call==32 && rows[0].rr==i+1);
   for(unsigned j=0;j<32;j++)values[32*i+j]=state.pcm[j];
 }
 assert(state.level==1984 && state.phase==128);
 fw_midi batch[5]={{144,50,100},{128,50,0},{144,50,100},{144,50,0}};
 fw_block b{{128,48000,32},batch,5};
 assert(!pulse213(&state,&b)&&state.phase==128);
 b.count=4;
 assert(pulse213(&state,&b)==32&&!state.gate);
 b.clock.frames=31;
 assert(!pulse213(&state,&b)&&state.phase==160);
 stop213(&state);
 assert(!state.phase&&!state.level&&!state.gate);
 for(auto x:state.pcm)assert(!x);
 return values;
}
#ifndef __EMSCRIPTEN__
int main(){
 auto samples=replay();
 for(int i=0;i<128;i++)printf("%d\n",samples[i]);
}
#endif
