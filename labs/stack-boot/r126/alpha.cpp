// Optional Alpha example. Keep the sender in the foreground. The audio owner
// publishes a complete meter by value and immediately starts a fresh one.
#include "gaps.hpp"
namespace example {
using namespace gaps;
struct Player {
    Sender sender;
    Meter meter;
    Packet tx;
    Player(u32 epoch,u32 firstBlock) : meter{epoch,firstBlock} {}
    // One callback per actual 48-frame stereo dry block.
    bool audio(u32 epoch,u32 number,const int16_t* stereo){
        return meter.push(epoch,number,stereo);
    }
    // Call after a Hello exchange on R104 Bus. A false return means stay dry.
    // Send tx via Bus::start only when idle. Complete the exchange via poll.
    bool prepare(const Meter& snapshot,u32 epoch,u32 scene,u32 bar,u32 boundary){
        return sender.prepare(tx,snapshot,epoch,scene,bar,boundary);
    }
    bool ready(const Packet& rx,u32 now,Packet& layer){
        auto& link=sender.link;
        return link.receive(rx,now)==Accepted && link.take(layer,now);
    }
    // Invoke only when both owners are quiescent. In a running player signal
    // each owner to invalidate its own state and drain queued layers.
    void cancel(){
        meter.lost();
        sender.link.cancel();
    }
};
// Emit both sides of the example for the offline Cortex-M33 object size check.
bool block(Player& p,u32 epoch,u32 number,const int16_t* pcm){
    return p.audio(epoch,number,pcm);
}
bool request(Player& p,const Meter& snapshot,u32 epoch,u32 scene,u32 bar,u32 boundary){
    return p.prepare(snapshot,epoch,scene,bar,boundary);
}
bool receive(Player& p,const Packet& rx,u32 now,Packet& layer){
    return p.ready(rx,now,layer);
}
static_assert(sizeof(Player)==224);
}
