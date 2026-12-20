#include "instrument.hpp"
#include <cassert>
#include <cstdio>

int main() {
    using namespace r48;
    Owners owner;
    Piano synth;
    auto input = [&](uint8_t source, unsigned serial, uint8_t status, uint8_t key, uint8_t value) {
        auto &port = owner.ports[source];
        return owner.receive({port.generation, serial, source, port.path, status, key, value}, synth);
    };
    assert(owner.route(2, USB, synth) == Invalid);
    assert(input(0, 1, 0x90, 60, 127) == Stale);
    assert(owner.route(0, USB, synth) == Changed);
    assert(owner.route(0, USB, synth) == None);
    assert(owner.route(1, TDM, synth) == Changed);
    assert(input(0, 0, 0x90, 60, 100) == Invalid);
    assert(input(0, 1, 0x90, 128, 100) == Invalid);
    assert(input(0, 1, 0x90, 60, 128) == Invalid);
    assert(input(0, 1, 0xff, 0, 0) == Invalid);
    assert(input(0, 1, 0xb0, 63, 99) == Invalid);
    assert(input(0, 1, 0x90, 60, 96) == Attack);
    assert(input(0, 1, 0x90, 60, 96) == Duplicate);
    assert(input(0, 2, 0x90, 60, 99) == Attack); // retrigger in place
    assert(!owner.voices[1].velocity);
    assert(input(0, 3, 0x9f, 60, 96) == Attack);
    assert(input(1, 1, 0x90, 60, 96) == Attack);
    assert(input(0, 4, 0xb0, 64, 64) == Pedal);
    assert(input(0, 5, 0x80, 60, 100) == Deferred);
    assert(input(0, 6, 0x90, 60, 0) == Orphan);
    assert(input(0, 7, 0x8f, 60, 0) == Release);
    assert(input(1, 2, 0x90, 60, 0) == Release);
    assert(owner.voices[0].velocity == 99 && !owner.voices[0].down);
    assert(!owner.voices[1].velocity && !owner.voices[2].velocity);
    assert(owner.route(0, TDM, synth) == Changed);
    assert(owner.receive({2, 8, 0, USB, 0xb0, 64, 0}, synth) == Stale);
    assert(owner.receive({3, 8, 0, USB, 0xb0, 64, 0}, synth) == Stale);
    assert(input(0, 4, 0xb0, 64, 0) == Duplicate);
    assert(input(0, 8, 0xb0, 64, 63) == Pedal);
    assert(!owner.voices[0].velocity);
    for (unsigned i = 0; i < Capacity; ++i)
        assert(input(0, i+9, 0x90, i+60, 127) == Attack);
    assert(input(1, 3, 0x90, 60, 100) == Full);
    for (int i = 0; i < 2048; ++i) {
        auto v = synth.next();
        assert(v >= -16256 && v <= 16256);
    }
    assert(input(0, 17, 0x90, 65, 0) == Release);
    assert(input(1, 4, 0x90, 60, 100) == Attack);
    assert(owner.route(0, Disconnected, synth) == Changed);
    assert(owner.route(0, TDM, synth) == Changed);
    assert(owner.receive({3, 18, 0, TDM, 0x90, 60, 100}, synth) == Stale);
    assert(input(0, 1, 0x90, 60, 127) == Attack);
    assert(input(0, 2, 0xb0, 64, 127) == Pedal);
    assert(synth.next() != 0);
    assert(owner.panic(synth) == Silenced);
    assert(owner.panic(synth) == None);
    for (auto v : owner.voices) assert(!v.velocity);
    assert(!owner.ports[0].pedal);
    assert(input(0, 3, 0x90, 60, 100) == Muted);
    assert(owner.route(1, USB, synth) == Changed);
    assert(owner.resume() == Resumed);
    assert(owner.resume() == None);
    assert(owner.receive({6, 3, 0, TDM, 0x90, 60, 100}, synth) == Stale);
    assert(input(0, 3, 0x80, 60, 0) == Orphan);
    for (int i = 0; i < 256; ++i) assert(!synth.next());
    assert(input(1, 5, 0x90, 60, 100) == Attack);
    std::puts("Receiver passed identity, capacity, sustain, route and Panic checks.");
}
