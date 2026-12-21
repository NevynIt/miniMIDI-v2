#pragma once
#include <cstdint>

// Offline deterministic stereo instrument. A triangle with a short decay.
// The mute is applied at the mix, downstream of all note events.
namespace music {
constexpr int N=96000, Delay=6000, Hit=4800;
struct Event { int frame,status,key,velocity; };
#include "score.hpp"
constexpr int velocities[]={100,55,92,80,113,67,104,75};
inline int tone(int frame,int hz,int amplitude,int length){
    if(frame<0 || frame>=length) return 0;
    int x=(frame*hz)%48000;
    int wave=x<12000?x:x<36000?24000-x:x-48000;
    return (wave*amplitude/12000)*(length-frame)/length;
}
inline void bravo(int16_t* out,int omit,bool even){
    for(int i=0;i<8;i++){
        int amplitude=140*(even?96:velocities[i]);
        for(int j=0;j<12000;j++){
            int y=tone(j,147,amplitude,Hit);
            if(i==omit) y=0;
            out[2*(i*12000+j)]=int16_t(y);
            out[2*(i*12000+j)+1]=int16_t(y*3/4);
        }
    }
}
inline void charlie(const int16_t* in,int16_t* out){
    for(int i=0;i<2*N;i++) out[i]=i<2*Delay?0:int16_t(in[i-2*Delay]/2);
}
inline void dry(int16_t* out,int omit){
    bravo(out,omit,false);
    for(unsigned i=0;i<4;i+=2){
        auto v=reed[i];
        int len=reed[i+1].frame-v.frame;
        for(int j=0;j<len;j++){
            int y=tone(j,v.key==62?294:349,v.velocity*32,len);
            out[(v.frame+j)*2]+=y/2;
            out[(v.frame+j)*2+1]+=y;
        }
    }
}
}
