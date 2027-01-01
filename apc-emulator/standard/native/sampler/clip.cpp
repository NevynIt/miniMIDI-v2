// Four-voice PCM instrument. Command = MIDI note, value = velocity (0 releases).
// The browser prepares PCM, pitch increments and a validated loop in clip.hpp.
#include "module.hpp"
#include "clip.hpp"

struct Clip : mm::Module<Clip> {
  static constexpr unsigned frames=sizeof(pcm)/sizeof(*pcm);
  static_assert(frames>0&&frames<=24000,"PCM exceeds the project limit");
  static_assert(loopEnd<=frames&&(!loopEnd||loopStart<loopEnd),"Invalid PCM loop");
  int init() {
    for(int i=0;i<16;++i)state()[i]=0;
    for(int i=0;i<128;++i)midi<0>()[i]=0;
    return mm::Ok;
  }
  int command(int key,int velocity) {
    if(key<0||key>127||velocity<0||velocity>127)return mm::BadValue;
    int* chosen=nullptr;
    for(int i=0;i<4;++i){
      auto* v=state()+4*i;
      if(v[1]==key&&v[2]){chosen=v;break;}
      if(!v[2]||(!chosen&&v[3]))chosen=v;
    }
    if(!velocity){
      if(chosen&&chosen[1]==key&&chosen[2])chosen[3]=256;
    }else{
      if(!chosen)return -6;
      chosen[0]=0;
      chosen[1]=key;
      chosen[2]=velocity;
      chosen[3]=0;
    }
    midi<0>()[key]=static_cast<mm::u8>(velocity);
    return mm::Ok;
  }
  int process() {
    auto output=audio<1>();
    int mix[mm::frames]{};
    for(int j=0;j<4;++j){
      auto* v=state()+4*j;
      if(!v[2])continue;
      unsigned position=v[0];
      const unsigned increment=step[v[1]];
      for(unsigned i=0;i<mm::frames;++i){
        const unsigned n=position>>16;
        if(n>=frames){midi<0>()[v[1]]=0;v[2]=0;break;}
        const int weight=(position>>2)&16383;
        const unsigned next=loopEnd&&n+1==loopEnd?loopStart:n+1;
        const int y=next<frames?pcm[next]:0;
        int sample=(pcm[n]*(16384-weight)+y*weight)>>14;
        sample=(sample*v[2])/127;
        if(v[3]){
          sample=(sample*v[3])>>8;
          if(!--v[3]){v[2]=0;break;}
        }
        mix[i]+=sample;
        position+=increment;
        if constexpr(loopEnd!=0){
          if(position>=(loopEnd<<16))
            position=(loopStart<<16)+(position-(loopEnd<<16))%((loopEnd-loopStart)<<16);
        }
      }
      v[0]=static_cast<int>(position);
    }
    // Keep constant headroom for four simultaneous full-scale voices.
    // The PCM table and gain per voice stay unchanged as keys come and go.
    for(unsigned i=0;i<mm::frames;++i){
      const int sample=mix[i]/4;
#if MM_FORMAT == 1
      output[i]=static_cast<short>(sample);
#else
      output[i]=mm::from_float(sample*(1.f/32768));
#endif
    }
    return mm::Ok;
  }
  int stop(){
    auto output=audio<1>();
    for(unsigned i=0;i<mm::frames;++i)output[i]=mm::Sample{};
    return init();
  }
};
MM_EXPORT(Clip)
