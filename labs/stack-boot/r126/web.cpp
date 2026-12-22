#include "music.hpp"
#include "listen.hpp"

// Offline workbench, no I/O. Tap 0 = envelope, 1 = A Main, 2 = C Main.
namespace {
int16_t input[2*music::N],voice[2*music::N],answer[music::N];
uint32_t view[10];
}
extern "C" int16_t* soundInput(){ return input; }
extern "C" int16_t* haloTrack(){ return answer; }
extern "C" uint32_t* evaluate(int tap,int mute){
    if(tap<0 || tap>2 || mute< -1 || mute>7) return nullptr;
    if(tap==2){
        music::bravo(voice,mute,true);
        music::charlie(voice,input);
    }else music::dry(input,mute);
    const auto m=tap==0?demo::local(input):
        demo::passive(input,tap==1?r120::Role::A:r120::Role::C);
    auto r=demo::deliver(m);
    for(unsigned i=0;i<8;i++) view[i]=m.e.bin[i];
    view[8]=view[9]=8;
    std::memset(answer,0,sizeof answer);
    for(unsigned i=0;i<r.count;i++){
        auto v=r.notes[i];
        view[v.key==74?8:9]=v.step/2;
        for(int j=0;j<v.length*6000;j++)
            answer[v.step*6000+j]=int16_t(music::tone(j,v.key==74?587:880,v.velocity*100,v.length*6000));
    }
    return view;
}
