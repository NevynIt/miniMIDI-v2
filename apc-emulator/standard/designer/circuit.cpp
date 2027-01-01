// Portable Circuit scene player. R192 clock and R198 track cut rules.
// Q15 approximation of the R194 oscillator, mixer and low-pass patch fields.
#include "module.hpp"
#include "patch.hpp"
namespace circuit {
using mm::u8;
using mm::u32;
constexpr unsigned header=32+256*8;
static u32 read32(const u8* b) {
  return b[0]|u32(b[1])<<8|u32(b[2])<<16|u32(b[3])<<24;
}
static int clip(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
static const u8 *media,*sessionData,*events;
static unsigned time,frames,count,mode,idx,muted,started;
struct Drum {
  const u8* pcm;
  unsigned pos,frac,step,size;
  int level;
  int next(){
    if(pos>=size)return 0;
    const auto read=[&](unsigned j){
#ifdef MM_LOG_PCM
      return int(logPcm[pcm[j]]);
#else
      const u8* p=pcm+2*j;
      return int(short(p[0]|p[1]<<8));
#endif
    };
    const int a=read(pos),b=pos+1<size?read(pos+1):0;
    int x=a+(((b-a)*int(frac>>1))>>15);
    frac+=step;pos+=frac>>16;frac&=65535;
    return (x*level)>>7;
  }
};
static Drum drums[8];
static int wave(unsigned kind,unsigned x,int width){
  if(!kind||kind>=14)return sine[x>>24];
  const int a=int(x>>16)-32768;
  if(kind==1)return 32767-2*(a<0?-a:a);
  if(kind==2)return a;
  return int(x>>24)<width?32767:-32767;
}
struct Voice {
  unsigned phase[2],step[2],age;
  int level,note,env,filter;
  bool held;
  void attack(const u8* patch,int k,int velocity) {
    *this={};note=k;held=true;level=velocity;age=++started;
    for(int i=0;i<2;++i){
      const int pitch=clip(k+12*(patch[35]-64)+patch[42+i*9]-64,0,127);
      const unsigned step0=increments[pitch];
      const int cents=patch[43+i*9]-64;
      step[i]=step0+int(step0>>13)*cents*7;
    }
  }
  int next(const u8* p,unsigned& seed){
    if(!level)return 0;
    if(held)env=clip(env+512-4*p[70],0,32767);
    else if((env-=1+((127-p[73])>>1))<=0){level=0;return 0;}
    int w[2];
    for(int i=0;i<2;i++){
      const u8* osc=p+36+i*9;
      const int width=osc[0]==13?128:osc[0]==12?13+osc[2]*230/127:(12-osc[0])*26;
      w[i]=wave(osc[0],phase[i],width);
      phase[i]+=step[i];
    }
    seed=1664525u*seed+1013904223u;
    int dry=(w[0]*p[54]+w[1]*p[55]+((w[0]*w[1])>>15)*p[56]+
        (int(seed>>16)-32768)*p[57])>>8;
    filter+=((dry-filter)*(1+p[64]))>>7;
    return ((((p[63]<2?filter:dry-filter)*level)>>8)*env)>>15;
  }
};
static Voice synth[2][6];
static unsigned seed;
static const u8* patch(unsigned t){return sessionData+(mode==2?0:0x26d14+t*340);}
static void start(const u8* e,mm::Frame& f){
  const unsigned t=e[4],k=e[6],v=e[5]==144?e[7]:0;
  if(t>7||k>127||v>127)return;
  if(mode==1||(mode==0&&t>=2&&t<6)){
    if(!v)return;
    const unsigned field=read32(e+8);
    if(field>=read32(media+20))return;
    unsigned id=sessionData[field];
    if(id==255)id=sessionData[mode==1?167190+t*41:0x26fbc+(t-2)*11];
    const unsigned offset=read32(media+32+8*id),length=read32(media+36+8*id);
#ifdef MM_LOG_PCM
    if(offset>=mediaSize||length>mediaSize-offset)return;
#else
    if(offset>=mediaSize||length>(mediaSize-offset)/2)return;
#endif
    // Exactly one active sample per track, including across chain boundaries.
    drums[t]={media+offset,0,0,mode==1?speeds[clip(int(k)-36,0,72)]:65536u,length,int(v)};
  } else if(t<2){
    Voice* slot=synth[t];
    for(auto& a:synth[t]){
      if(!v&&a.note==int(k))a.held=false;
      if(patch(t)[32]==2&&(!a.level||a.age<slot->age))slot=&a;
    }
    if(v)slot->attack(patch(t),k,v);
  } else if(mode==0)f.midi[t-6].notes[k]=v;
}
struct Player: mm::Module<Player> {
  int init(){
    if(!frame().reserved)return mm::BadValue;
    media=reinterpret_cast<const u8*>(frame().reserved);
    if(read32(media)!=0x3153434d||read32(media+4)!=mediaSize)return mm::BadValue;
#ifdef MM_LOG_PCM
    if(read32(media+24)!=1)return mm::BadValue;
#endif
    mode=read32(media+8);frames=read32(media+12);count=read32(media+16);
    const unsigned size=read32(media+20);
    if(mode>2||size!=(mode==0?160780u:mode==1?169092u:340u)||
       header+size>mediaSize||count>(mediaSize-header-size)/12||!frames||frames>2880000)return mm::BadValue;
    sessionData=media+header;events=sessionData+size;
    if(mode<2&&(read32(sessionData)!=(mode?0x45535552u:0x52455355u)||read32(sessionData+4)!=size))return mm::BadValue;
    seed=1;idx=time=muted=started=0;
    __builtin_memset(drums,0,sizeof drums);__builtin_memset(synth,0,sizeof synth);
    frame().midi[0]={};frame().midi[1]={};
    return mm::Ok;
  }
  int command(int code,int value){
    if(code<0||code>7||(value!=0&&value!=1))return mm::BadCommand;
    if(value)muted|=1u<<code;else muted&=~(1u<<code);
    return mm::Ok;
  }
  int process(){
    auto out=audio<1>();
    for(unsigned i=0;i<32;++i){
      if(time>=frames){out[i]=0;continue;}
      while(idx<count&&read32(events+idx*12)<=time)start(events+12*idx++,frame());
      int sum=0;
      for(unsigned t=0;t<8;++t){
        int x=drums[t].next();
        if(t<2&&mode!=1)for(auto& a:synth[t])if(a.level)x+=a.next(patch(t),seed);
        if(!(muted&(1u<<t)))sum+=x;
      }
      out[i]=short(clip(sum>>2,-32768,32767));++time;
    }
    result(idx);
    return mm::Ok;
  }
  int stop(){
    frame().audio[1]={};frame().midi[0]={};frame().midi[1]={};return mm::Ok;
  }
};
}
#ifndef MM_IN_RACK
MM_EXPORT(circuit::Player)
#endif

