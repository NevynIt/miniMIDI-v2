// The same patch parameters and Q32/Q15 tables as Firmware Designer.
#pragma once
#include "module.hpp"
#include "tables.hpp"
using mm::u8;
using mm::u32;
using minimidi::tables::steps;
using minimidi::tables::wave;
inline int bound(int n,int lo,int hi){return n<lo?lo:n>hi?hi:n;}
inline short sat(int n){return short(bound(n,-32768,32767));}
struct Program {
  unsigned short attack,fall,sustain,ratio,index,pulse,cutoff,sweep,noise,bend,tone;
  u8 engine,partials,kit;
  unsigned short weight[8];
};
#include "patches.hpp"
// Use the catalogue's C++ classes directly. Their normal rack entry points
// remain independent, while the APC supplies its own shared voice pool.
#define MINIMIDI_BENCHMARK
#include "minimidi.hpp"
namespace kit {
#include "kit.hpp"
}
namespace drums {
#include "drums.hpp"
}

struct Voice {
  u32 phase,mod;
  int low,res;
  unsigned short age;
  u8 slot,stop,key,program,velocity;
  bool wanted,strike;
  int drum[5];

  void play(int* buf){
    const Program& p=patch[program];
    if(p.kit){
      bool alive=p.kit==1?kit::SoundKitModule::playVoice(buf,drum,key,velocity,strike,wave)
                         :drums::SoundDrumsModule::playVoice(buf,drum,key,velocity,strike,wave);
      if(!alive)velocity=0;
      strike=false;
      return;
    }
    const int fade=bound(32767-(int(age)-int(p.attack))*p.fall,0,32767);
    const int env=age<p.attack?((age+1)*32767/p.attack):bound(fade,p.sustain,32767);
    if(age<8192)++age;
    if(!env)return;
    const int volume=(env*velocity)>>7;
    const unsigned f=steps[key];
    if(p.engine==0){
      const unsigned mf=(f>>10)*p.ratio;
      const int amount=(p.index*fade)>>15;
      for(int i=0;i<32;++i){
        phase+=f;mod+=mf;
        int offset=wave[mod>>24]*amount>>15;
        buf[i]+=(wave[((phase>>24)+offset)&255]*volume)>>17;
      }
    }else if(p.engine==1){
      int partials=p.partials;
      while(partials&&f>0x7fffffffu/partials)--partials;
      for(int i=0;i<32;++i){
        phase+=f;
        int sample=0;
        for(int h=0;h<partials;++h)if(p.weight[h])
          sample+=wave[(phase*(h+1))>>24]*p.weight[h];
        buf[i]+=((sample>>10)*volume)>>17;
      }
    }else if(p.engine==2){
      const int cutoff=p.cutoff+(p.sweep*fade>>15);
      for(int i=0;i<32;++i){
        phase+=f;
        int raw=(int(phase>>16)-32768)*(256-p.pulse)+(phase>>31?32767:-32767)*p.pulse;
        low+=((raw/256-low)*cutoff)>>8;
        res+=((low-res)*cutoff)>>8;
        buf[i]+=(res*volume)>>17;
      }
    }else{
      const unsigned inc=(f>>10)*(p.tone+((p.bend*fade)>>15));
      for(int i=0;i<32;++i){
        phase+=inc;
        mod=1664525u*mod+1013904223u;
        int sample=(wave[phase>>24]*(256-p.noise)+(int(mod>>16)-32768)*p.noise)>>8;
        buf[i]+=(sample*volume)>>17;
      }
    }
  }
};

// Independent instrument settings. Key selection happens before the register fan-out.
struct Part {
  unsigned short active;
  u8 layer[16],fx[8],enabled,poly,gain,outs,ins;
  u8 tx[2],rx[2];
  bool muted,skip;
  u8 returns;
  void reset(int i,int preset){
    constexpr u8 standard[16]={0,8,2,3,4,9,10,11,12,13,14,15,28,29,64,68};
    for(int j=0;j<16;++j)layer[j]=standard[j];
    if(preset)layer[0]=(preset*8+i)%64;
    for(int j=0;j<8;++j)fx[j]=j%4;
    active=i==0?(preset?1:3):0;
    poly=4;gain=92;outs=1;
  }
  int midi(int n,int& v)const{
    constexpr signed char offset[8]={12,-12,7,0,0,-7,4,0};
    for(int j=0;j<4;++j)if(enabled&(1<<j)){
      int id=fx[j];n+=offset[id];
      if(id==3)v=(v+1)>>1;
      if(id==4)v=bound(v*3/2,1,127);
      if(id==7)v=100;
    }
    return n;
  }
};
struct Rack {
  Part part[16];
  u8 direct[8];
  bool follow;
  void preset(int index){
    __builtin_memset(this,0,sizeof *this);
    follow=true;
    for(int i=0;i<16;++i)part[i].reset(i,index);
  }
};
struct Hit {u8 note,velocity;};
struct Step {Hit hits[4];};  // zero is empty, 1..128 represent all MIDI keys
struct Song {
  Step track[16][5][32];
  u8 pattern[16];
  unsigned short bpm;
  void preset(int index){
    __builtin_memset(this,0,sizeof *this);
    bpm=108+index*4;
    constexpr u8 tune[16]={60,64,67,71,72,67,64,62,57,60,64,67,71,67,64,59};
    for(int i=0;i<16;++i)track[0][0][2*i].hits[0]={u8(tune[(i+index)&15]+1),96};
  }
};
struct Key {u8 pitch,src,vel;bool up,fresh;};
struct Sound {
  Voice voices[48];
  int low[16];
  // Two shared returns, 128 ms tape delay and four unequal room taps.
  short tape[1536],comb[4][384];
  int cursor[4],head,tail;
  unsigned usedBuses,usedLinks,active;
  int send1[32],send2[32],bus[8][32];
  short previous[8][32],link[16][32];
  void clear(){__builtin_memset(this,0,sizeof *this);}
  void work(Part* parts,short* pcm,int monitor){
    const unsigned prior=usedBuses;
    for(int j=0;j<8;++j)if(prior&(1<<j))
      for(int i=0;i<32;++i)previous[j][i]=sat(bus[j][i]);
    usedBuses=0;
    for(int s=0;s<16;++s){
      const Part& part=parts[s];
      if(part.muted||(!(active&(1u<<s))&&!(part.returns&prior)&&!part.rx[1])){
        usedLinks&=~(1u<<s);continue;
      }
      int buf[32]={};bool used=false;
      for(auto& v:voices)if(v.velocity&&v.slot==s){v.play(buf);used=true;}
      if(part.returns)for(int b=0;b<8;++b)if(part.returns&prior&(1<<b)){
        for(int i=0;i<32;++i)buf[i]+=previous[b][i]/2;
        used=true;
      }
      if(part.rx[1])for(int j=0;j<16;++j)if((usedLinks&(1u<<j))&&parts[j].tx[1]==part.rx[1]){
        for(int i=0;i<32;++i)buf[i]+=link[j][i];
        used=true;
      }
      if(!used){usedLinks&=~(1u<<s);continue;}
      if(part.tx[1])usedLinks|=1u<<s;else usedLinks&=~(1u<<s);
      if(!tail&&(part.enabled&240)){
        __builtin_memset(send1,0,sizeof send1);
        __builtin_memset(send2,0,sizeof send2);
      }
      for(int i=0;i<32;++i){
        int x=sat(buf[i])*part.gain>>7;
        if(part.enabled&240)for(int j=4;j<8;++j)if(part.enabled&(1<<j))switch(part.fx[j]){
          case 0: low[s]+=(x-low[s])>>3;x=low[s];break;
          case 1: x=sat(x*4);break;
          case 2: tail=4000;send1[i]+=x;break;
          case 3: tail=4000;send2[i]+=x;break;
          case 4: low[s]+=(x-low[s])>>2;x+=x-low[s];break;
          case 5: low[s]+=(x-low[s])>>5;x=low[s];break;
          case 6: if(monitor&1)x=0;break;
          case 7: if(!(monitor&1))x=0;break;
        }
        buf[i]=x;
        if(part.tx[1])link[s][i]=sat(x);
      }
      for(int b=0;b<8;++b)if(part.outs&(1<<b)){
        if(usedBuses&(1<<b))for(int j=0;j<32;++j)bus[b][j]+=buf[j];
        else __builtin_memcpy(bus[b],buf,sizeof buf);
      }
      usedBuses|=part.outs;
    }
    const bool routed=usedBuses&(1u<<monitor);
    if(!tail){
      for(int i=0;i<32;++i)pcm[i]=routed?sat(bus[monitor][i]):0;
      return;
    }
    --tail;
    for(int i=0;i<32;++i){
      int wet=0;
      for(int j=0;j<4;++j){
        constexpr int lengths[4]={251,283,337,383};
        int& c=cursor[j];int y=comb[j][c];
        comb[j][c]=sat(send2[i]+(y*3>>2));wet+=y;
        if(++c==lengths[j])c=0;
      }
      int y=tape[head];
      if((i%8)==7){
        int sum=0;for(int j=0;j<8;++j)sum+=send1[i-j];
        tape[head]=sat((sum>>3)+y/2);
        if(++head==1536)head=0;
      }
      int dry=routed?bus[monitor][i]:0;
      pcm[i]=sat(dry+y/2+(wet>>3));
    }
    __builtin_memset(send1,0,sizeof send1);
    __builtin_memset(send2,0,sizeof send2);
  }
};
