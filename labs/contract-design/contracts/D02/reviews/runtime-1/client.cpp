#include "contract.hpp"
#include <cstdio>
using namespace minimidi;
#define CHECK(x) do { if (!(x)) return __LINE__; } while(false)

int main() {
    constexpr auto ok = Delivery::ok;
    alignas(64) MidiWindow cells[4];
    Track<MidiWindow,4,1> seq;
    CHECK(seq.prepare(cells,3));
    for (Byte key=48; key<58; ++key)
        CHECK(schedule(seq,127,2,{0x90,key,85})==ok);
    CHECK(schedule(seq,128,2,{0x90,48,0})==ok);
    CHECK(seq.read() && seq.read()->size()==10 && (*seq.read())[9].offset==31);
    CHECK(seq.advance(4));
    CHECK(schedule(seq,127,2,{0x80,48,0})==Delivery::unavailable);
    auto notes=seq.read();
    MidiWindow live{}, mix{}, selected{};
    CHECK(notes && live.append(7,{0x90,48,111})==ok);
    CHECK(mix.merge(*notes,live)==ok && mix.size()==2);
    CHECK(mix[0].message.release() && mix[1].message.b==111);
    CHECK(selected.select(mix,7)==ok && selected.size()==1);
    std::printf("release=%d retrigger=%u port=%u\n",mix[0].message.release(),
                unsigned(mix[1].message.b), unsigned(selected[0].port));
    while (live.room()) CHECK(live.append(7,{0xf8,0,0})==ok);
    CHECK(mix.merge(*notes,live)==Delivery::full && mix.size()==2);
    auto result=live.append(7,{0x80,48,32});
    CHECK(result==Delivery::full && live.size()==51);
    std::printf("full=%d preserved=%u\n",result==Delivery::full,mix.size());

    Endpoint<ByteStream> serial(9);
    auto s=serial.attach();
    auto io=serial.access(s);
    Byte command[]={42,0}, reply[2]{};
    CHECK(io && io->rx.write(command,2) && io->rx.read(reply,2));
    CHECK(reply[0]==42 && reply[1]==0 && io->tx.write(reply,2));
    CHECK(serial.detach(s));
    auto next=serial.attach();
    auto fresh=serial.access(next);
    CHECK(fresh && !serial.access(s) && fresh->tx.size()==0);
    std::printf("stale=%d tx=%u\n",!serial.access(s),fresh->tx.size());
}
