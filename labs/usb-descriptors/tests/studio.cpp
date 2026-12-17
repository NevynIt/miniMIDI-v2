#include "studio.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

using namespace dsp;
std::string read(const char* path) {
    std::ifstream f(path);
    assert(f);
    return {std::istreambuf_iterator<char>(f), {}};
}
int main() {
    Rack rack;
    assert(rack.add(read("dsp-vm/examples/keys.rack")));
    mm::Keys keys;
    mm::Effects effects;
    auto program = assemble(read("dsp-vm/examples/ring.dsp"));
    assert(program);
    VM ring(std::move(program.program));
    std::vector<Event> events;
    auto send = [&](int type, int key, int velocity, int channel = 1) {
        events.push_back({0, type, 1, channel, key, velocity});
        int code = type == Event::On ? 0x90 : type == Event::Off ? 0x80 : 0xb0;
        keys.midi(code + channel - 1, key, velocity);
    };
    for (int block = 0; block < 560; ++block) {
        switch (block) {
        case 0:
            for (int n : {48, 55, 60, 64, 67, 71})
                send(Event::On, n, n + 30);
            break;
        case 9:
            send(Event::CC, 64, 127);
            send(Event::Off, 60, 0);
            break;
        case 13:
            send(Event::CC, 64, 0);
            break;
        case 19:
            send(Event::On, 74, 127);
            send(Event::On, 76, 45, 2);
            break;
        case 24:
            send(Event::CC, 74, 110);
            send(Event::CC, 71, 100);
            break;
        case 35:
            send(Event::On, 76, 0, 2);
            send(Event::CC, 123, 0);
            break;
        case 135:
            assert(keys.active() == 0);
            send(Event::On, 0, 127);
            send(Event::On, 127, 1);
            break;
        case 151:
            send(Event::CC, 120, 0);
            send(Event::CC, 73, 125);
            send(Event::CC, 72, 127);
            break;
        case 180:
            send(Event::On, 66, 100);
            send(Event::On, 66, 88);
            break;
        case 202:
            send(Event::Off, 66, 0);
            break;
        case 300:
            send(Event::CC, 123, 0);
            break;
        case 460:
            send(Event::CC, 120, 0);
            break;
        }
        assert(rack.begin(64, nullptr, events) && rack.run());
        events.clear();
        Sample output[64];
        keys.render(output);
        ring.begin(64);
        auto input = ring.buffer(Input);
        for (int i = 0; i < 64; i++)
            input.data[i] = Sample((block * 64 + i) * 739);
        assert(ring.run());
        for (int i = 0; i < 64; i++) {
            Sample expected = encode(rack.output(0, i));
            if (output[i] != expected) {
                std::cerr << "Keys frame " << block * 64 + i << ": " << output[i] << " expected " << expected
                          << "\n";
                return 1;
            }
            assert(effects.process(input.data[i], true, false) == ring.buffer(Output).data[i]);
        }
    }
    assert(keys.active() == 0);
    effects.reset();
    int late = 0, tail = 0;
    for (int i = 0; i < 144000; i++) {
        Sample y = effects.process(i == 0 ? 30000 : 0, false, true);
        if (i > 2000 && i < 24000)
            late += std::abs(y);
        if (i > 96000)
            tail += std::abs(y);
    }
    assert(late > 1000 && !tail);
    for (int i = 0; i < 6000; i++)
        effects.process(20000, true, true);
    effects.reset();
    for (int i = 0; i < 6000; i++)
        assert(!effects.process(0, true, true));
    for (int i = 0; i < 129; i++)
        keys.midi(0x90, 60, 100);
    assert(keys.active() == 0);
    keys.midi(0x90, 60, 100);
    assert(keys.active() == 1);
    keys.reset();
    assert(keys.active() == 0);
    std::cout << "Fixed16 Keys and Robot voice match DSP-VM for 35840 frames, reverb tail and panic passed\n";
}
