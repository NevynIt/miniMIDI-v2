#pragma once
#include "dsp/program.hpp"

// Mono bus X. Bind a small, checked subset of DVM instructions while parked.
// Like Rack::runChains, use the actual VM kernels without a per-sample dispatch
// loop. Keep only the bound calls and words, never pointers into the upload.
namespace studio {
struct Fx {
    static_assert(DSP_FIXED && DSP_PRECISION == 16);
    bool load(dsp::Program&& p) {
        Fx next;
        if (!next.bind(p)) return false;
        *this = next;
        return true;
    }
    void clear() { *this = {}; }
    void reset() {
        for (auto& s : stages) s.words[0] = 0;
    }
    void cc(unsigned key, unsigned value) {
        if (key > 127 || value > 127) return;
        for (unsigned n = 0; n < count; ++n)
            if (stages[n].cc == key)
                stages[n].words[1] = dsp::toWord(dsp::midiLevel(value));
    }
    bool loaded() const { return count != 0; }

#if defined(PICO_ON_DEVICE) && defined(__GNUC__) && !defined(__clang__)
    __attribute__((section(".time_critical.studio_fx"), noinline, optimize("O3")))
#endif
    bool process(int16_t* mono) {
        if (!mono || !count) return false;
        for (unsigned n = 0; n < count; ++n) {
            auto& stage = stages[n];
            if (stage.kind == Low || stage.kind == High) {
                auto pole = stage.kernel->group;
                const bool high = stage.kind == High;
                for (int i = 0; i < 64; ++i) {
                    const auto dry = mono[i];
                    const auto filtered = pole(dry, stage.words);
                    mono[i] = high ? dsp::sub(dry, filtered) : filtered;
                }
            } else {
                const auto amount = dsp::fromWord(stage.words[1]);
                if (stage.kind == Gain) {
                    for (int i = 0; i < 64; ++i) mono[i] = dsp::scale(mono[i], amount);
                } else if (stage.kind == Sub) {
                    for (int i = 0; i < 64; ++i) mono[i] = dsp::sub(mono[i], amount);
                } else {
                    auto run = stage.kernel->run;
                    for (int i = 0; i < 64; ++i) mono[i] = run(mono[i], amount);
                }
            }
        }
        return true;
    }

private:
    friend struct FxImage; // Offline R12 binding for the SRAM-only bench and WASM.
    enum Kind : uint8_t { Scalar, Low, High, Gain, Sub };
    struct Stage {
        const dsp::Native* kernel = nullptr;
        dsp::Word words[2]{}; // pole memory and amount, or just a scalar operand
        uint8_t cc = 255;
        Kind kind = Scalar;
    };
    Stage stages[4]{};
    unsigned count = 0;

    static bool operand(Stage& s, const dsp::Program& p, unsigned arg) {
        if (arg >= dsp::Constants) {
            s.words[1] = p.literals[arg - dsp::Constants];
            return true;
        }
        if (arg >= dsp::RegCount) return false;
        const auto& r = p.regs[arg];
        if (r.kind != "param" || r.low != 0 || r.high != 1 || r.curve != -1) return false;
        s.cc = uint8_t(r.cc);
        s.words[1] = dsp::toWord(dsp::encode(r.initial));
        return true;
    }

    bool bind(const dsp::Program& p) {
        using namespace dsp;
        if (p.inputs != 1 || p.outputs != 1 || p.midiInputs() || p.midiOutputs() ||
            p.code.size() > 24 || !validate(p).empty()) return false;
        for (const auto& b : p.buffers)
            if (b.size) return false;
        const auto& code = p.code;
        const auto start = p.entry("sample");
        if (start < 0 || p.labels.size() != unsigned(1 + (start != 0)) ||
            (start && (p.entry("block") != 0 || start < 2 || start > 5 ||
                       code[start-1].op != Op::ret))) return false;
        // A pole's coefficient is assigned once per block with MOV. Each
        // pole owns one memory cell, so no two stages may use the same bank.
        unsigned used = 0;
        for (int i = 0; i < start-1; ++i)
            if (code[i].op != Op::mov) return false;
        unsigned pc = unsigned(start);
        if (pc + 3 >= code.size() || code[pc].op != Op::read ||
            code[pc].a != X || code[pc].b != 0) return false;
        ++pc;
        while (pc + 2 < code.size()) {
            if (count == 4) return false;
            auto& s = stages[count++];
            auto ins = code[pc++];
            // Recognise the exact dry-minus-lowpass idiom as one highpass.
            bool high = ins.op == Op::mov && ins.a == Y && ins.b == X;
            if (high) {
                if (pc + 5 > code.size()) return false;
                ins = code[pc++];
                auto sub = code[pc++], mov = code[pc++];
                if (sub.op != Op::sub || sub.a != Y || sub.b != X ||
                    mov.op != Op::mov || mov.a != X || mov.b != Y) return false;
            }
            if (!high && (ins.op == Op::mul || ins.op == Op::sub)) {
                if (ins.a != X || !operand(s,p,ins.b)) return false;
                s.kind = ins.op == Op::mul ? Gain : Sub;
                continue;
            }
            if (ins.op != Op::native || ins.b != X) return false;
            s.kernel = native(ins.a);
            if (!s.kernel) return false;
            if (s.kernel->name == "pole") {
                s.kind = high ? High : Low;
                if (p.regs[ins.c].initial != 0) return false;
                int i = 0;
                for (; i < start-1; ++i)
                    if (code[i].a == ins.c+1) break;
                if (i >= start-1 || (used & (1u<<i)) || !operand(s,p,code[i].b)) return false;
                used |= 1u<<i;
            } else if (high || !s.kernel->run || !operand(s,p,ins.c)) return false;
        }
        return count && used == (start ? (1u << (start-1)) - 1 : 0u) &&
               pc + 2 == code.size() && code[pc].op == Op::write &&
               code[pc].a == 0 && code[pc].b == X && code[pc+1].op == Op::ret;
    }
};
} // namespace studio
