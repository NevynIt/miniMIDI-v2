#include "contract.hpp"
#include <cstdio>
using namespace minimidi;
#define CHECK(test) do { if (!(test)) return __LINE__; } while (false)

int main() {
    constexpr auto ok = Delivery::ok;
    constexpr auto key = note<Pitch::Fs,4>();
    static_assert(key==66 && MidiWindow::fits(48,3) && !MidiWindow::fits(48,4));
    Byte port{};
    CHECK(preparePort(255,port) && !preparePort(256,port) && port==255);
    MidiWindow motion{}, keys{}, mix{}, isolated{};
    for (Byte i=0; i<48; ++i)
        CHECK(motion.append(1,{0xb0,74,i},i/2)==ok);
    CHECK(keys.append(port,{0x90,key,0},12)==ok);
    CHECK(keys.append(port,{0x90,key,97},12)==ok);
    CHECK(keys.append(port,{0xb0,64,0},31)==ok);
    CHECK(mix.merge(motion,keys)==ok && mix.size()==51);
    CHECK(mix[25].message.b==25 && mix[26].message.release() && mix[27].message.b==97);
    CHECK(isolated.select(mix,port)==ok && isolated.size()==3);
    std::printf("key=%u release=%d velocity=%u pedalFrame=%u\n",
        unsigned(isolated[0].message.a), isolated[0].message.release(),
        unsigned(isolated[1].message.b), unsigned(isolated[2].offset));
    // Inject unexpected live pressure after testing the offline admission rule.
    CHECK(keys.append(port,{0x80,key,42},31)==ok);
    auto fault=mix.merge(motion,keys);
    CHECK(fault==Delivery::full && keys[3].message.release() && mix.size()==51);
    std::printf("full=%d prior=%u retained=%u\n", fault==Delivery::full,
                mix.size(), unsigned(keys[3].message.b));
    Endpoint<ByteStream> cable(8);
    auto old=cable.attach();
    auto io=cable.access(old);
    Byte buf[64]{};
    buf[63]=123;
    CHECK(io && io->rx.write(buf,63) && io->rx.read(buf,63));
    CHECK(io->rx.write(buf,64) && !io->rx.write(buf,1));
    buf[63]=0;
    CHECK(io->rx.read(buf,64) && buf[63]==123 && io->tx.write(buf,64));
    CHECK(cable.detach(old));
    auto next=cable.access(cable.attach());
    CHECK(next && !cable.access(old) && !next->tx.size());
    std::printf("wrapped=%u pending=%u\n",unsigned(buf[63]),next->tx.size());
}
