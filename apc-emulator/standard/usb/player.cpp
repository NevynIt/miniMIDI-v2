// MM2 module. Command 0..127 is a key. Other commands carry cable/status/key.
#include "instrument.hpp"
static Instrument instrument;
struct Player : mm::Module<Player> {
  int init(){instrument.init();return mm::Ok;}
  int command(int code,int value){
    if(code==0x415043){result(0x41504331);return mm::Ok;}
    return instrument.event(code,value);
  }
  int process(){
    auto& f=frame();
    short buffer[32];
    instrument.render(buffer,midi(0),midi(1),f.audio[3].bytes);
#if MM_FORMAT == 1
    __builtin_memcpy(f.audio[1].bytes,buffer,64);
#else
    for(int j=0;j<32;++j)audio(1)[j]=mm::from_float(buffer[j]*(1.f/32768));
#endif
    result(instrument.slot);
    return mm::Ok;
  }
  int stop(){instrument.panic();return mm::Ok;}
};
MM_EXPORT(Player)
