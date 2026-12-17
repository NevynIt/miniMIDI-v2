// Specialize DSP-VM's stock Keys and Robot voice patches for 48 kHz Fixed16.
// Run the original program to get the control values and note increments instead
// of shipping its parser, floating point tuning or parameter maps on the RP2040.
#include "dsp/rack.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
using namespace dsp;
std::string read(const char* path) {
    std::ifstream file(path);
    if (!file)
        throw std::runtime_error(path);
    return {std::istreambuf_iterator<char>(file), {}};
}
template <class F> void table(const char* name, F fn) {
    std::cout << "constexpr uint32_t " << name << "[]={";
    for (int i = 0; i < 128; i++)
        std::cout << uint32_t(fn(i)) << "u,";
    std::cout << "};\n";
}
void field(const char* name, uint32_t value) {
    std::cout << "constexpr uint32_t " << name << "=" << value << "u;\n";
}
int main() {
    Rack rack;
    if (!rack.add(read("dsp-vm/examples/keys.rack")))
        throw std::runtime_error(rack.error);
    auto robot = assemble(read("dsp-vm/examples/ring.dsp"));
    if (!robot)
        throw std::runtime_error(robot.error);
    VM ring(std::move(robot.program));
    ring.begin(1);
    if (!ring.run())
        return 1;
    auto& vm = *rack.parts.front().vm;
    auto& state = vm.state().r;
    std::cout << "#pragma once\n#include <cstdint>\nnamespace keys {\n";
    field("voices", rack.parts.size());
    field("carrier", ring.state().r[2]);
    field("colour", state[12]);
    std::vector<Word> gains;
    for (auto ins : vm.program().code)
        if (ins.op == Op::mul && ins.a == X && ins.b >= Constants)
            gains.push_back(vm.program().literals.at(ins.b - Constants));
    if (gains.size() != 2 || rack.parts.size() != 6)
        throw std::runtime_error("Unexpected Keys patch layout");
    field("fundamental", gains[0]);
    field("gain", gains[1]);
    auto loss = [&] { return std::round((1 - vm.factor(13)) * (1u << 24)); };
    auto count = [&](int reg) { return std::max(1., std::round(vm.value(reg) * 48000)); };
    field("loss", loss());
    field("rise", count(16));
    field("fall", count(17));
    field("hold", encode(vm.value(18)));
    field("tail", count(19));
    table("step", [&](int n) {
        Event events[] = {{0, Event::Panic}, {0, Event::On, 1, 1, n, 100}};
        if (!rack.begin(1, nullptr, events) || !rack.run() || !state[2])
            throw std::runtime_error("Keys attack");
        return state[2];
    });
    table("velocity", [&](int n) { return encode(n / 127.); });
    table("cc74", [&](int n) {
        vm.midi(74, n);
        return state[12];
    });
    table("cc71", [&](int n) {
        vm.midi(71, n);
        return loss();
    });
    table("cc73", [&](int n) {
        vm.midi(73, n);
        return count(16);
    });
    table("cc72", [&](int n) {
        vm.midi(72, n);
        return count(19);
    });
    std::cout << "}\n";
}
