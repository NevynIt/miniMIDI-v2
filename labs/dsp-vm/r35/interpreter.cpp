#include "abi.hpp"
#include "workspace.hpp"
#include <cstring>
#include "dispatch.inc"
unsigned dsp::PoolTrial::process(Block35 *c, const Instruction *ins, Operator op) {
    if (ins[0].op != Op::native || ins[1].op != Op::write || ins[2].op != Op::ret)
        return 0;
    auto id = ins[0].a;
    k.id = id;
    k.group = op;
    k.cost = id == 7 ? 15 : id == 4 ? 49 : id == 5 ? 48 : 45;
    vm.kernels[id] = &k;
    vm.fetch = {ins, 3};
    auto count = id == 7 ? 6 : 21;
    for (int i = 0; i < count; i++)
        vm.s.r[i] = c->op[i];
    vm.begin(32);
    bool ok = vm.run() && vm.t.steps == 96;
    // Nothing in the persistent workspace may retain an address in movable code.
    vm.kernels[id] = nullptr;
    k.group = nullptr;
    vm.fetch = {};
    if (!ok)
        return 0;
    for (int i = 0; i < count; i++)
        c->op[i] = vm.s.r[i];
    return envelope(c, samples);
}
extern "C" __attribute__((section(".entry.vm"))) unsigned interpret(Block35 *c) {
    return static_cast<dsp::PoolTrial *>(c->workspace)
        ->process(c, static_cast<const dsp::Instruction *>(c->program), c->kernel);
}
