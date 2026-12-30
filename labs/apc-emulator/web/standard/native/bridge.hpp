// Run an editable rack kernel inside one movable MM2 group.
// Kernel arithmetic is Q15. Only this boundary adapts to the chosen wire format.
#pragma once
#include "module.hpp"

namespace rack {
using minimidi::Window;
inline short capture(mm::Sample s) {
#if MM_FORMAT == 1
  return s;
#else
  float a=mm::to_float(s);
  return a!=a?0:a>=1?32767:a<=-1?-32768:static_cast<short>(a*32768);
#endif
}
inline mm::Sample send(short a) {
#if MM_FORMAT == 1
  return a;
#else
  return mm::from_float(a*(1.f/32768));
#endif
}

struct Entry : mm::Module<Entry> {
  // 0..63 belong to the DSP. Two held-note command inputs use words 64..127.
  mm::u8* keysFor(int bus) {
    return reinterpret_cast<mm::u8*>(state()+64+bus*32);
  }

  int* workspace(){
#ifdef RACK_PRIVATE_WORDS
    static int words[RACK_PRIVATE_WORDS];
    return words;
#else
    return state();
#endif
  }
  int init() {
#ifdef RACK_PRIVATE_WORDS
    for(unsigned i=0;i<RACK_PRIVATE_WORDS;++i)workspace()[i]=0;
#endif
    for(unsigned i=0;i<132;++i)state()[i]=0;
    for(int i=0;i<4;++i)params()[i]=settings[i].initial;
    return mm::Ok;
  }
  int command(int code,int value) {
    if(code>=0&&code<256) {
      if(value<0||value>127)return mm::BadValue;
      const int bus=code>>7;
      keysFor(bus)[code&127]=static_cast<mm::u8>(value);
      state()[128+bus]=1;
    }else if(code>=256&&code<260) {
      const auto& p=settings[code-256];
      if(value<p.low||value>p.high)return mm::BadValue;
      params()[code-256]=value;
    }else if(code==260||code==261) {
      state()[130+code-260]=value;
    }else return mm::BadCommand;
    return mm::Ok;
  }
  void read(Window& w,unsigned bus) {
    const auto* notes=state()[128+bus]?keysFor(bus):midi(bus);
    for(int i=0;i<128;++i)w.notes[i]=notes[i];
    auto in=audio(bus*2);
    for(int i=0;i<32;++i)w.audio[i]=capture(in[i]);
    w.value=state()[130+bus];
  }
  void write(const Window& w,unsigned bus) {
    auto out=audio(bus*2+1);
    for(int i=0;i<32;++i)out[i]=send(w.audio[i]);
    auto* notes=midi(bus);
    for(int i=0;i<128;++i)notes[i]=w.notes[i];
  }
  int process() {
    Window a,b,out{},second{};
    read(a,0);
    read(b,1);
    minimidi::Block c{&a,&b,&out,&second,{params()[0],params()[1],params()[2],params()[3]},workspace()};
    rack_process(c);
    write(out,0);
    write(second,1);
    result(out.value);
    leds(static_cast<unsigned>(second.value));
    return mm::Ok;
  }
  int stop() {
    Window empty{};
    write(empty,0);
    write(empty,1);
    leds(0);
    return mm::Ok;
  }
};
}
MM_EXPORT(rack::Entry)
