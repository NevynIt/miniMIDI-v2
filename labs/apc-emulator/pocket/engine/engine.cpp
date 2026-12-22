// Linux instrument using the released R101 / R105 renderer. A local Halo
// worker provides the musical answer normally computed on Delta.
#include "r105/answer.hpp"
#include "player_view.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
struct Instrument {
    r101::Digital port;
    r97::Speaker<r101::Digital> sink{port};
    r101::Player<r101::Digital> player{sink};
    r105::Answer halo;
    r101::Ingress<r101::Digital> ingress{sink};
    int sent[55]{};
    void receive(unsigned cable, unsigned status, unsigned note, unsigned value) {
        if(cable>1 || note>127 || value>127)return;
        if(!cable && status==176 && (note==120||note==123)){
            player.release(0);
            return;
        }
        r96::Event e{};
        e.origin=r96::Origin::Apc;
        e.session=1;
        e.cable=cable;
        e.status=status;
        e.data1=note;
        e.data2=value;
        auto t=ingress.observe(e);
        player.service();
        e.epoch=t.epoch;
        e.play=t.play;
        player.dispatch(e);
        player.service();
    }
    void lamps(int fd) {
        for(int i=0;i<55;++i) {
            int v=player.p.lamp(i);
            if(v==sent[i])continue;
            auto packet=live::panelPacket(i,v);
            if(write(fd,packet.data()+1,3)!=3)break;
            sent[i]=v;
        }
    }
    Instrument() { player.init(); halo.enabled=true; }
    void render(int16_t *pcm) {
        player.service();
        player.score();
        halo.before(player.p.m);
        player.p.m.render(pcm,48);
        auto &w=halo.wire;
        if(w.state==r105::Exchange::Posted){
            w.packet=halo::compose(w.packet,52);
            w.state=r105::Exchange::Returned;
        }
    }
};
int main(int argc,char **argv){
    static Instrument band;
    const bool live=argc==2 && !strcmp(argv[1],"live");
    if(!live && !band.player.start(0))return 1;
    int feedback=-1, display=-1;
    r113::PlayerView view;
    bool apc=getenv("MINIMIDI_APC");
    if(getenv("MINIMIDI_OLED")){
        display=atoi(getenv("MINIMIDI_OLED"));
        fcntl(display,F_SETFL,O_NONBLOCK);
    }
    if(live){
        fcntl(0,F_SETFL,O_NONBLOCK);
        if(getenv("MINIMIDI_LAMPS")){
            feedback=atoi(getenv("MINIMIDI_LAMPS"));
            fcntl(feedback,F_SETFL,O_NONBLOCK);
        }
    }
    int16_t pcm[96];
    for(unsigned n=0;live || n<r101::endFrame/48;++n){
        if(live){
            static unsigned char msg[4]; static unsigned used;
            for(int i=0;i<24;i++){
                int got=read(0,msg+used,4-used);
                if(!got)return 0;
                if(got<0)break;
                used+=got;
                if(used<4)break;
                used=0;
                band.receive(msg[0],msg[1],msg[2],msg[3]);
            }
        }
        band.render(pcm);
        if(display>=0){
            unsigned peak=0;
            for(auto x:pcm)if(unsigned(abs(int(x)))>peak)peak=abs(int(x));
            view.publish(band.player,band.halo,peak,r113::Bank::Flash);
            if(n%200==0){
                auto v=view.read(apc,false);
                v.delta=r113::Delta::Off;
                uint8_t bytes[1024];
                for(int j=0;j<8;++j)r113::draw::Row{bytes+128*j}.paint(v,j);
                (void)!write(display,bytes,sizeof bytes);
            }
        }
        if(feedback>=0 && n%20==0)band.lamps(feedback);
        if(fwrite(pcm,1,sizeof pcm,stdout)!=sizeof pcm) return 2;
    }
}
