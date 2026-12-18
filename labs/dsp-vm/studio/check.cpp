// Run from build-studio with the reduced Ensemble DSP snapshot, no USB device.
#include "glass.hpp"
#include "fx.hpp"
#include "dsp/rack.hpp"
#include "../pico/usb/tide.hpp"
#include <cassert>
#include <fstream>
#include <iostream>

using E = dsp::Event;
static std::string read(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    assert(f);
    return {std::istreambuf_iterator<char>(f), {}};
}
static dsp::Program program(const std::string& src) {
    auto result = dsp::assemble(src);
    if (!result) std::cerr << result.error << '\n';
    assert(result);
    auto b = dsp::save(result.program);
    assert(b.size() <= 2048);
    auto p = dsp::load(b.data(), b.size());
    assert(p);
    return std::move(p.program);
}
static std::vector<dsp::Message> pending;
void studio::emit(unsigned row, unsigned status, unsigned a, unsigned b) {
    assert(row == 2 && (status == 144 || status == 128) && a < 128 && b < 128);
    pending.push_back({uint8_t(status),uint8_t(a),uint8_t(b),3,1});
}
void studio::controller(unsigned port, unsigned cc, unsigned value) {
    assert(port == 1 && cc == 1 && value <= 127);
    pending.push_back({176,1,uint8_t(value),3,1});
}

static void glass() {
    const auto src = read("../studio/glass.rack");
    dsp::Rack built, rack, solo;
    assert(built.add(src));
    auto packed = built.package();
    assert(rack.loadPackage(packed) && rack.parts.size() == 6 && rack.shared[3].size() == 18);
    for (auto& p : rack.parts) assert(p.vm->accelerated() && p.group == 0);
    dsp::VM insert(program(read("HARMONY.DSP")),48000);
    const auto ref=read("../examples/harmony.rack");
    assert(solo.add(ref.substr(0,ref.find("@part Chimes"))+"@part Tide Keys mix\n"+
                    read("../pico/usb/tide.dsp")+ref.substr(ref.find("@route "))));
    studio::Glass score;
    engine::tide::Player original;
    original.reset();
    int attacks=0, releases=0;
    score.start();
    for (unsigned step=0;step<128;step++) {
        if (step) { score.tick(79); score.tick(48); assert(score.step()==step-1); score.tick(1); }
        assert(score.step()==step && score.section()==step/16 && score.automatic());
        std::vector<E> toRack;
        for (auto m : pending) {
            insert.incoming.clear();
            if (m.status==176) assert(insert.midi(m.data1,m.data2));
            else assert(insert.incoming.append(m));
            insert.begin(1);
            assert(insert.run());
            for (unsigned i=0;i<insert.outgoing.count;i++) {
                auto msg=insert.outgoing.get(i);
                assert(msg.attack() || msg.release());
                attacks+=msg.attack();
                releases+=msg.release();
                toRack.push_back({0,msg.attack()?E::On:E::Off,1,1,msg.data1,msg.data2});
            }
        }
        pending.clear();
        // Compare dry PCM with the standalone driver's original score,
        // panel curves, on-rack Harmony and voice allocation.
        for(int b=0;b<96;b++) {
            E input[engine::tide::capacity];
            auto n=original.input({},solo,input,[](int,int,int){});
            assert(solo.begin(64,nullptr,{input,n}) && solo.run());
            assert(rack.begin(64,nullptr,toRack) && rack.run());
            toRack.clear();
            for(unsigned j=0;j<6;j++){
                auto& p=rack.parts[j];
                auto& q=solo.parts[j+1];
                assert(!p.disabled && !q.disabled && p.asleep==q.asleep);
                if (p.asleep) continue;
                auto a=p.vm->buffer(dsp::Output), r=q.vm->buffer(dsp::Output);
                assert(a.size==64 && r.size==64);
                if (!std::equal(a.data,a.data+64,r.data)) {
                    std::cerr<<"Mismatch at step "<<step<<" block "<<b<<" voice "<<j<<'\n';
                    std::abort();
                }
            }
        }
    }
    assert(attacks==114 && releases==114);
    score.tick(128+256);
    assert(score.step()==2 && pending.size()==3);
    pending.clear();
    score.lead();
    assert(!score.automatic() && pending.size()==2 && pending[0].release() && pending[1].release());
    pending.clear();
    score.tick(20000);
    score.stop();
    assert(pending.empty() && score.step()==0);
    E chord[6];
    for(int j=0;j<6;++j) chord[j]={0,E::On,1,1,48+3*j,100};
    rack.reset();
    assert(rack.begin(64,nullptr,chord) && rack.run());
    for (auto& p:rack.parts) {
        auto buffer=p.vm->buffer(dsp::Output);
        assert(!p.asleep && !p.disabled && std::any_of(buffer.data,buffer.data+64,[](auto x){return x!=0;}));
    }
    std::cout<<"Glass: "<<packed.size()<<" B, six sounding voices, 114 attacks, dry PCM matches all 786432 frames\n";
}

static void effects() {
    studio::Fx fx;
    std::array<int16_t,64> audio{};
    assert(!fx.process(audio.data()));
    for (const char* name:{"ember","air","velvet","octave"}) {
        const auto src=read(std::string("../studio/")+name+".dsp");
        dsp::VM vm(program(src));
        assert(fx.load(program(src)));
        unsigned noise=13877;
        for (int k=-1;k<128;k++) {
            if(k>=0) {
                for (auto cc:{74,71,7}) {
                    int value=(cc==71?127-k:cc==7?k*3%128:k);
                    fx.cc(cc,value);
                    assert(vm.midi(cc,value));
                }
            }
            vm.begin(64);
            for(auto& x:audio) { noise=noise*1664525u+1013904223u; x=int16_t(noise>>16); }
            audio[0]=-32768;
            audio[1]=32767;
            std::copy(audio.begin(),audio.end(),vm.buffer(dsp::Input).data);
            assert(vm.run() && fx.process(audio.data()));
            assert(std::equal(audio.begin(),audio.end(),vm.buffer(dsp::Output).data));
        }
        std::cout<<name<<" matches interpreter at default and 128 CC settings\n";
    }
    auto retained=fx;
    for (const char* body : {"jmp sample", "mul x, y", "native fm2, x, osc",
                             "mul x, 1\nmul x, 1\nmul x, 1\nmul x, 1\nmul x, 1",
                             "native pole, x, tone", "mov y, x", "read x, 0"}) {
        auto p=program(std::string(".io 1 1\n.group osc auto fm2\n.group tone auto pole\nsample:\nread x, 0\n")+body+"\nwrite 0, x\nret\n");
        assert(!fx.load(std::move(p)));
    }
    assert(!fx.load(program(read("HARMONY.DSP"))));
    auto other=audio;
    assert(fx.process(audio.data()) && retained.process(other.data()) && audio==other);
    fx.reset();
    audio.fill(0);
    assert(fx.process(audio.data()));
    for(auto x:audio) assert(x==0);
    fx.clear();
    audio[0]=42;
    assert(!fx.process(audio.data()) && audio[0]==42);
    std::cout<<"FX rejection, retention, reset, bypass passed\n";
}
int main() { glass(); effects(); }
