#include "engine.hpp"
#include <cstring>

namespace dsp {
#define FLASH_DATA __attribute__((section(".r16_data"), aligned(16)))
#include "programs.inc"
#undef FLASH_DATA

struct Trial {
    static bool bind(VM &v, std::span<const Instruction> code, bool script) {
        v.fetch = code;
        return v.valid && (v.chain.count == (script ? 0u : 1u)) &&
               code.size_bytes() == v.p.code.size() * sizeof(Instruction) &&
               !std::memcmp(code.data(), v.p.code.data(), code.size_bytes());
    }

    static bool run(VM &vm, bool xip) {
        vm.begin(32);
        return xip ? vm.runFlash() : vm.run();
    }

    static bool chain(VM &vm) {
        constexpr unsigned length = 32;
        constexpr int frame = 0, frames = 32;
        vm.prepare(frames);
        if (!vm.chain.count || length * vm.chain.cost > unsigned(2048 + 512 * frames) - vm.t.cost)
            return false;
#include "chain.inc"
        return true;
    }

    static Word *regs(VM &vm) { return vm.s.r.data(); }
    static const Sample *output(VM &vm) { return vm.mem[Output].data(); }
};
} // namespace dsp

namespace r16 {
using namespace dsp;
namespace {
std::unique_ptr<VM> machines[2];
VM *vm;
unsigned mode;
bool flash, valid;

__attribute__((noinline)) void direct(Word *op, unsigned &env, bool held, int32_t *sum) {
    auto fm = native(7)->group;
    for (unsigned j = 0; j < 32; ++j)
        sum[j] += (int(fm(0, op)) * gain(env, held)) >> 11;
}
} // namespace

bool select(unsigned engine, bool flashText, bool flashProgram) {
    if (engine > Fused || ((flashText || flashProgram) && engine > Pair))
        return false;
    mode = engine;
    flash = flashText;
    valid = true;
    if (engine >= Direct)
        return true;
    bool script = mode == Script;
    auto &machine = machines[script];
    using Code = std::span<const Instruction>;
    Code data = script ? Code(scriptRam) : Code(pairRam);
    if (!machine) {
        auto program = std::make_shared<Program>();
        (script ? scriptInit : pairInit)(*program);
        program->code.assign(data.begin(), data.end());
        program->lines.resize(data.size());
        machine = std::make_unique<VM>(program, 48000);
    }
    vm = machine.get();
    if (flashProgram)
        data = script ? Code(scriptFlash) : Code(pairFlash);
    return Trial::bind(*vm, data, script);
}

bool good() { return valid; }

void render(Word *op, unsigned &env, bool held, int32_t *sum) {
    if (mode == Fused)
        return fused(op, env, held, sum);
    if (mode == Direct)
        return direct(op, env, held, sum);
    // The only persistent registers in these hooks are the two FM triples.
    // Time-share a workspace for one private 32-frame invocation per voice.
    auto *r = Trial::regs(*vm);
    std::memcpy(r, op, 6 * sizeof(Word));
    if (!(mode == Chain ? Trial::chain(*vm) : Trial::run(*vm, flash))) {
        valid = false;
        return;
    }
    std::memcpy(op, r, 6 * sizeof(Word));
    const auto *out = Trial::output(*vm);
    for (unsigned j = 0; j < 32; ++j)
        sum[j] += (int(out[j]) * gain(env, held)) >> 11;
}
} // namespace r16
