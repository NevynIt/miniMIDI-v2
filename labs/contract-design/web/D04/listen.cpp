#include "contract.hpp"
using namespace minimidi;
using namespace minimidi::calls;
using namespace minimidi::processing;

namespace {
constexpr unsigned step=5760, frames=16*step;
Sample output[2*frames];
// Synthetic one-shots prepared outside playback. One turn is 65536.
Sample kick[4800], rim[2400];
void prepareSounds() {
    constexpr Sample sine[]={
        0,1998,3918,5690,7240,8514,9460,10044,
        10240,10044,9460,8514,7240,5690,3918,1998,
        0,-1998,-3918,-5690,-7240,-8514,-9460,-10044,
        -10240,-10044,-9460,-8514,-7240,-5690,-3918,-1998};
    Count phase=0;
    for (int i=0;i<4800;++i) {
        kick[i]=Sample(sine[phase>>11]*(4800-i)/4800);
        phase=Count(phase+82+(i<800 ? (800-i)/4 : 0));
    }
    for (int i=0;i<2400;++i)
        rim[i]=Sample((sine[(i*3)%32]+sine[(i*2)%32])*(2400-i)/4800);
}
}

// Level 4 selects dry. Levels 1..3 select a Q1.15 trim.
// Rebuild a fresh plan per edit. Only this offline consumer owns output.
extern "C" Sample* render(unsigned level,unsigned onTime) {
    if (!level || level>4 || onTime>1) return nullptr;
    prepareSounds();
    const Clip source[]={{kick,4800,0},{rim,2400,0}};
    const Kit bank{source,2,1};
    Loads<1> loads;
    Loads<1>::Ticket owner,echo;
    Byte index{};
    Clip reply{},plan[2]{};
    if (lookup(bank,0,plan[0])!=Status::ok ||
        loads.submit(1,owner)!=Status::accepted ||
        loads.start(index,echo)!=Status::ok ||
        lookup(bank,index,reply)!=Status::ok) return nullptr;
    if (onTime && loads.finish(echo,reply)!=Status::ok) return nullptr;
    if (atHit(loads,owner,plan[1])!=(onTime?Status::ok:Status::late)) return nullptr;
    if (!onTime) {
        Clip drained{};
        if (loads.finish(echo,reply)!=Status::ok ||
            loads.poll(owner,drained)!=Status::ok) return nullptr;
    }

    Routes<2> routes;
    Trim trim;
    Job<Sampler<1>> drums;
    Job<Gain<>> gain;
    if (level<4 && (trim.set(level*8192)!=Status::ok ||
                    routes.request(1)!=Status::accepted)) return nullptr;
    if (drums.prepare({plan,2,1})!=Result::ok || gain.prepare({})!=Result::ok)
        return nullptr;
    for (unsigned frame=0;frame<frames;frame+=32) {
        const auto wet=routes.boundary();
        const unsigned tick=frame/step;
        const Byte key=Byte(tick%2);
        // Even steps carry the pulse. Four offbeats answer on the rim.
        MidiWindow hits{};
        if (frame%step==0 && (!key || tick==3 || tick==7 || tick==9 || tick==15))
            if (hits.append(1,{0x90,key,96})!=Delivery::ok) return nullptr;
        Pcm block{};
        if (drums.pb(frame/32,{&hits,&block})!=Result::ok) return nullptr;
        if (wet && gain.pb(frame/32,{&block,&block,trim.get()})!=Result::ok)
            return nullptr;
        for (unsigned i=0;i<32;++i) {
            output[frame+i]=key?0:block.sample[i];
            output[frames+frame+i]=key?block.sample[i]:0;
        }
    }
    drums.stop();
    gain.stop();
    return output;
}
