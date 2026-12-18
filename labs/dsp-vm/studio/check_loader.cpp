// Feed the browser's exact uploaded bytes into the integrator's real loader.
#define MM_STUDIO 1
#include "transfer.hpp"
#include "fx.hpp"
#include "loader.hpp"
#include <cassert>
#include <fstream>
#include <iostream>

static std::unique_ptr<dsp::VM> insert;
void band::replaceChord(dsp::VM* vm) { insert.reset(vm); }
static std::string read(const std::string& path) {
    std::ifstream src(path, std::ios::binary);
    assert(src);
    return {std::istreambuf_iterator<char>(src), {}};
}
int main() {
    using E = dsp::Event;
    dsp::Rack duo, tide;
    assert(duo.add(read("BAND.TXT")) && tide.add(read("../studio/glass.rack")));
    int counts[]={3,3,5,4,3};
    for (int i=0;i<5;i++) {
        unsigned slot=i%4+1;
        auto& rack=i==4?tide:duo;
        for(int j=0;j<counts[i];j++) {
            std::string stem=std::to_string(i)+"-"+std::to_string(j);
            auto packet=read(stem+".dvm");
            band::Transfer transfer;
            assert(transfer.begin(slot,packet.size()));
            std::ifstream chunks(stem+".chunks");
            std::string chunk;
            while(std::getline(chunks,chunk)) assert(transfer.append(chunk.c_str()));
            assert(transfer.size==transfer.expected);
            auto bytes=transfer.bytes;
            assert(!std::memcmp(bytes,packet.data(),packet.size()));
            auto source=dsp::assemble(read(stem+".dsp"));
            assert(source);
            auto binary=dsp::save(source.program);
            assert(binary.size()==packet.size() && std::equal(binary.begin(),binary.end(),bytes));
            assert(band::install(rack,bytes,packet.size(),slot));
            uint32_t hash=band::image(slot-1);
            assert(hash!=0);
            assert(!band::install(rack,bytes,packet.size(),slot%4+1));
            if (i==1 || i==0) assert(!band::install(tide,bytes,packet.size(),slot));
            if (i==4) assert(!band::install(duo,bytes,packet.size(),slot));
            assert(hash==band::image(slot-1));
            if(slot<3) {
                rack.reset();
                E keys[6]{};
                unsigned n=i==4?6:i+2;
                for(unsigned k=0;k<n;k++) keys[k]={0,E::On,int(slot),1,48+int(k)*3,101};
                assert(rack.begin(64,nullptr,{keys,n}) && rack.run());
                int sounding=0;
                for(auto& part:rack.parts) if (part.group==int(slot)-1) {
                    assert(part.vm->accelerated() && !part.disabled && !part.asleep);
                    auto buf=part.vm->buffer(dsp::Output);
                    assert(std::any_of(buf.data,buf.data+buf.size,[](auto x){return x!=0;}));
                    ++sounding;
                }
                assert(sounding==int(n));
                for(auto& m:keys) m.type=E::Off;
                assert(rack.begin(64,nullptr,{keys,n}) && rack.run());
                for(int b=0;b<600;b++) assert(rack.begin(64,nullptr,{})&&rack.run());
                for(auto& part:rack.parts) assert(part.asleep&&!part.disabled);
            } else if (slot==3) {
                // Both attacks and releases must transform the same way.
                int expected[5][3]={{62,66,69},{60,64,67},{60,67,72},{57},{36}};
                for(int command:{144,128}) {
                    insert->incoming.clear();
                    auto key=uint8_t(j==3?63:j==4?48:60);
                    assert(insert->incoming.append({uint8_t(command),key,100,3,1}));
                    insert->begin(1);
                    assert(insert->run() && insert->outgoing.count==(j<3?3u:1u));
                    for(unsigned k=0;k<insert->outgoing.count;k++) {
                        auto m=insert->outgoing.get(k);
                        assert(m.status==command && m.data1==expected[j][k]);
                    }
                }
            } else {
                int16_t block[64]={12345};
                assert(band::custom.process(block) && block[0]!=0);
                band::custom.cc(7,0);
                assert(band::custom.process(block));
                for(auto sample:block) assert(sample==0);
            }
            std::cout<<stem<<" loaded, rendered and released OK"<<std::endl;
        }
    }
}
