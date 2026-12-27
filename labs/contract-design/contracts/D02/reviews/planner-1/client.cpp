#include "D02/v1/contract.hpp"
#include <cstdio>
using namespace minimidi;
#define CHECK(test) do { if (!(test)) return __LINE__; } while (false)

int main() {
    using D = Delivery;
    Track<MidiWindow,4,1> seq;
    alignas(64) MidiWindow cells[4];
    bool bad = seq.prepare(cells,last_block);
    CHECK(!bad && seq.prepare(cells));
    constexpr Message on{0x90,60,101}, off{0x90,60,0};
    CHECK(schedule(seq,31,2,off)==D::ok && schedule(seq,32,2,on)==D::ok);
    CHECK(schedule(seq,30,2,on)==D::unordered && schedule(seq,64,2,on)==D::unavailable);
    Endpoint<MidiWindow> keys(61);
    auto s = keys.attach();
    auto io = keys.access(s);
    CHECK(io && io->rx.append(4,on,31)==D::ok);
    MidiWindow mix{}, solo{};
    MidiWindow boundary{};
    unsigned route = 256;
    auto result = boundary.append(route,on);
    std::printf("route=%u accepted=%d stored=%d\n",route,result==D::ok,
                boundary.size() ? int(boundary[0].port) : -1);
    // Characterize v1 narrowing before entry. The plan must exclude this binding.
    CHECK(result==D::ok && boundary.size()==1 && boundary[0].port==0);
    CHECK(mix.merge(*seq.read(),io->rx)==D::ok);
    const auto& synth = mix;
    const auto& recorder = mix;
    CHECK(synth.size()==2 && synth[0].message.release() && recorder[1].port==4);
    CHECK(solo.select(mix,2)==D::ok && solo.size()==1);
    CHECK(seq.advance(1) && schedule(seq,31,2,on)==D::unavailable);
    CHECK(seq.read()->size()==1 && (*seq.read())[0].offset==0);
    std::printf("badAccepted=%d tie=%u,%u offsets=%u,%u\n",bad,
                unsigned(mix[0].port),unsigned(mix[1].port),
                unsigned(solo[0].offset),unsigned((*seq.read())[0].offset));
    for (Byte k=0;k<10;++k)
        CHECK(io->tx.append(4,{0x90,Byte(48+k),99})==D::ok);
    while (io->tx.room()) CHECK(io->tx.append(4,{0xb0,1,55})==D::ok);
    bool full = io->tx.append(4,{0x80,48,20})==D::full;
    CHECK(full && mix.merge(io->tx,solo)==D::full && mix.size()==2);
    std::printf("burst=%u releaseRejected=%d retained=%u\n",io->tx.size(),full,mix.size());
    CHECK(keys.detach(s));
    auto next = keys.attach();
    CHECK(!keys.access(s) && keys.access(next) && !keys.access(next)->tx.size());
    Endpoint<ByteStream> serial(62);
    auto token = serial.attach();
    auto link = serial.access(token);
    Byte cmd[]{0,7}, reply[]{42}, out[3]{};
    CHECK(link && link->rx.write(cmd,2) && !link->rx.read(out,3));
    CHECK(link->tx.write(reply,1) && link->rx.read(out,2) && link->tx.read(out+2,1));
    CHECK(out[0]==0 && out[1]==7 && out[2]==42);
    std::printf("staleRejected=%d command=%d,%d reply=%d\n",!keys.access(s),out[0],out[1],out[2]);
    CHECK(serial.detach(token) && keys.detach(next));
}
