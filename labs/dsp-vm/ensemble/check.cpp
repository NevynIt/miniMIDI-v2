// Link the USB team's real loader and its constrained VM snapshot on the host.
#include "loader.hpp"
#include <cassert>
#include <fstream>
#include <iostream>

static std::unique_ptr<dsp::VM> chord;
void band::replaceChord(dsp::VM* vm) { chord.reset(vm); }
static std::string read(const std::string& path) {
    std::ifstream src(path, std::ios::binary);
    assert(src);
    return {std::istreambuf_iterator<char>(src), {}};
}
int main() {
    dsp::Rack rack;
    using E = dsp::Event;
    assert(rack.add(read("BAND.TXT")));
    for (int slot = 1; slot <= 3; ++slot) {
        for (int i = 0; i < 3; ++i) {
            std::string stem = std::to_string(slot) + "-" + std::to_string(i);
            auto packet = read(stem + ".dvm");
            auto bytes = reinterpret_cast<const uint8_t*>(packet.data());
            auto source = dsp::assemble(read(stem + ".dsp"));
            assert(source);
            auto expected = dsp::save(source.program);
            assert(expected.size() == packet.size() && std::equal(expected.begin(),expected.end(),bytes));
            assert(packet.size() <= 2048 && source.program.code.size() <= 256 && source.program.labels.size() <= 24);
            assert(band::install(rack, bytes, packet.size(), slot));
            assert(!band::install(rack, bytes, packet.size(), slot % 3 + 1));
            rack.reset();
            if (slot < 3) {
                E input[3]{};
                for(int v=0; v<=slot; ++v)
                    input[v] = {0, E::On, slot, 1, 60 + v*3, 104};
                assert(rack.begin(64, nullptr, {input, unsigned(slot+1)}) && rack.run());
                for(auto& part : rack.parts) if (part.group == slot-1) {
                    assert(!part.disabled && !part.asleep && part.vm->accelerated());
                    auto buf = part.vm->buffer(dsp::Output);
                    assert(std::any_of(buf.data, buf.data+64, [](auto s){return s!=0;}));
                }
                for(auto& event:input)event.type=E::Off;
                assert(rack.begin(64,nullptr,{input,unsigned(slot+1)}) && rack.run());
                for(int k=0;k<600;k++)assert(rack.begin(64,nullptr,{}) && rack.run());
                for(auto& part:rack.parts)assert(part.asleep && !part.disabled);
            } else {
                auto strike=[](bool down) {
                    chord->incoming.clear();
                    assert(chord->incoming.append({uint8_t(down ? 144 : 128),60,uint8_t(down ? 100 : 0),3,1}));
                    chord->begin(1);
                    assert(chord->run() && chord->outgoing.count==3);
                };
                strike(true);
                int pitch[][3]={{62,66,69},{60,64,67},{60,67,72}};
                for(int k=0;k<3;++k)assert(chord->outgoing.get(k).data1==pitch[i][k]);
                assert(chord->midi(1,127));
                chord->incoming.clear();
                chord->begin(1);
                assert(chord->run() && chord->outgoing.count==2);
                assert(chord->outgoing.get(0).release() && chord->outgoing.get(0).data1==pitch[i][1]);
                assert(chord->outgoing.get(1).attack() && chord->outgoing.get(1).data1==pitch[i][1]-1);
                strike(false);
                for(int k=0;k<3;++k) {
                    auto m=chord->outgoing.get(k);
                    assert(m.release() && m.data1==pitch[i][k]-(k==1));
                }
            }
            std::cout << stem << " " << packet.size() << " B loader and playback OK" << std::endl;
        }
    }
}
