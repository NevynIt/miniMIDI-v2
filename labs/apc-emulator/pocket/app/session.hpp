#pragma once
#include "../engine/engine.cpp"
#include <cmath>
#include <new>

// One instance per audio writer. The sample bank is filled before publication.
struct Session {
    Instrument band;
    static constexpr int limit=48000*20;
    int16_t samples[limit];
    int length=0;
    struct Voice { double position=0, step=0; int note=-1; float gain=0; bool release=false; };
    Voice voices[8];
    int next=0;
    void quiet() { for(auto &v:voices) v=Voice{}; }
    void event(unsigned x) {
        if (x==0xffffffff || x==0xfffffffe) {
            quiet();
            band.~Instrument();
            new (&band) Instrument();
            if(x==0xfffffffe) band.player.start(0);
            return;
        }
        int cable=x>>24, status=(x>>16)&255, n=(x>>8)&255, vel=x&255;
        if(n>127 || vel>127) return;
        if(cable==2) {
            if(status==144 && vel && length) {
                int i=next;
                for(int j=0;j<8;++j) if(voices[(next+j)%8].note<0) { i=(next+j)%8; break; }
                voices[i]={0,exp2((n-60)/12.0),n,vel/360.f,false};
                next=(i+1)%8;
            } else if(status==128 || status==144) {
                for(auto &v:voices) if(v.note==n) v.release=true;
            } else if(status==176 && (n==120||n==123)) quiet();
        } else if(cable==3 && !band.player.showing) {
            auto &p=band.player.p;
            if(status>=16 && status<24) {
                const int track=status-16;
                p.m.focusedKey(track,n,vel,0);
                if(vel)p.m.capture(track,n,vel);
            }
            if(status==24)p.m.input(0,176,64,vel);
            if(status==0 && n<=live::Detail) p.setPage(n);
            if(status==1 && n<8) {
                p.m.song.midi.wet[0]=1<<n;
                p.m.song.midi.dry[0]=0;
                p.focus(n);
                p.m.wire();
            }
            if(status==2 && n<8)p.m.song.strip[n].volume=vel;
            if(status==3 && n<8)p.m.song.strip[n].mute=vel?1:0;
        } else {
            if(cable==1 && status==144 && n==81) quiet();
            band.receive(cable,status,n,vel);
        }
    }
    void info(unsigned char *dst){
        band.player.p.keyLights(dst+10);
        auto &s=band.player.p.m.song;
        dst[0]=s.midi.wet[0]|s.midi.dry[0];
        dst[1]=0;
        for(int i=0;i<8;i++){
            dst[2+i]=s.strip[i].volume;
            if(s.strip[i].mute)dst[1]|=1<<i;
        }
    }
    unsigned render(int16_t *block, unsigned char *leds) {
        for(int i=0;i<384;i+=96) band.render(block+i);
        unsigned peak=0;
        for(int i=0;i<384;i+=2) {
            float mix=0;
            for(auto &v:voices) if(v.note>=0) {
                int k=int(v.position);
                if(k>=length || v.gain<0.0001f) { v.note=-1; continue; }
                int a=samples[k], b=k+1<length ? samples[k+1] : 0;
                mix+=v.gain*(a+(b-a)*float(v.position-k));
                v.position+=v.step;
                if(v.release) v.gain*=0.992f;
            }
            for(int j=i;j<i+2;++j) {
                int y=block[j]+int(mix);
                block[j]=y<-32768?-32768:y>32767?32767:y;
                if(unsigned(abs(int(block[j])))>peak) peak=abs(int(block[j]));
            }
        }
        auto &p=band.player;
        if(leds) for(int i=0;i<55;++i) {
            auto msg=live::panelPacket(i,p.p.lamp(i));
            memcpy(leds+3*i,msg.data()+1,3);
        }
        unsigned mode=p.p.m.panic ? 3 : p.showing ? 2 : p.p.m.seq.transport().playing ? 1 : 0;
        unsigned bar=p.showing ? 1+(p.cursor-1)/96000 : 0;
        return (mode<<28)|(bar<<24)|(p.p.page<<16)|peak;
    }
};
