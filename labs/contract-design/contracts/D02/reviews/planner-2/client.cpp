#include "D02/v2/contract.hpp"
#include <cstdio>
using namespace minimidi;
#define CHECK(x) do { if (!(x)) return __LINE__; } while (false)

int main() {
    constexpr auto ok = Delivery::ok;
    constexpr Byte key = note<Pitch::Fs,4>();
    static_assert(key == 66 && sizeof(ByteStream)==66);
    static_assert(MidiWindow::fits(49,2) && !MidiWindow::fits(50,2));
    Byte port{};
    CHECK(preparePort(255,port));
    bool bad = preparePort(256,port);
    CHECK(!bad && port==255);
    Endpoint<MidiWindow> keys(18);
    Endpoint<ByteStream> console(19);
    auto session = keys.attach(), line = console.attach();
    auto io = keys.access(session);
    auto serial = console.access(line);
    Byte request[]{7,0}, answer[]{42}, bytes[3]{};
    CHECK(io && serial && serial->rx.write(request,2) && serial->tx.write(answer,1));
    CHECK(io->rx.append(port,{0x90,key,0},31)==ok);
    CHECK(io->rx.append(port,{0x90,key,97},31)==ok);
    Track<MidiWindow,4,1> track;
    alignas(64) MidiWindow cells[4];
    CHECK(track.prepare(cells));
    for (Byte k=40;k<50;++k) CHECK(schedule(track,0,3,{0x91,k,80})==ok);
    for (Byte i=0;i<39;++i) CHECK(schedule(track,16,3,{0xb1,1,i})==ok);
    CHECK(schedule(track,32,3,{0x81,40,0})==ok);
    MidiWindow candidate = *track.read(), output{};
    CHECK(candidate.append(3,{0xb1,64,0},31)==ok);
    CHECK(output.merge(candidate,io->rx)==Delivery::full && !output.size());
    CHECK(candidate.size()==50 && keys.access(session)->rx.size()==2);
    // Separate admitted fixture without the additional pedal source.
    CHECK(output.merge(*track.read(),io->rx)==ok && output.size()==51);
    CHECK(output[49].message.release() && output[50].message.b==97);
    CHECK(io->tx.select(output,port)==ok && io->tx.size()==2);
    std::printf("badAccepted=%d port=%d accepted=%u tie=%d/%d\n",
                bad,port,output.size(),io->tx[0].message.b,io->tx[1].message.b);
    io->rx.clear();
    io->tx.clear();
    CHECK(track.advance(1));
    CHECK(!keys.access(session)->rx.size() && !io->tx.size());
    CHECK(track.read()->size()==1 && (*track.read())[0].offset==0);
    CHECK(keys.detach(session));
    auto next = keys.attach();
    CHECK(keys.access(next) && !keys.access(session));
    CHECK(serial->rx.read(bytes,2) && serial->tx.read(bytes+2,1));
    CHECK(bytes[0]==7 && !bytes[1] && bytes[2]==42);
    std::printf("nextOffset=%d staleRejected=%d command=%d,%d reply=%d\n",
                (*track.read())[0].offset,!keys.access(session),bytes[0],bytes[1],bytes[2]);
    CHECK(console.detach(line) && keys.detach(next));
}
