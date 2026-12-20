from pathlib import Path

out = Path("build-r35")
src = Path("src/native.cpp").read_text()
math = src[src.index("Sample wave(") : src.index("Sample pole(")]
i = math.index("  static constexpr uint32_t table[]")
j = math.index("  auto pair =", i)
math = math[:i] + math[j:].replace("table[", "packedLut[")
(out / "math35.hpp").write_text(
    '#include "dsp/numeric.hpp"\nnamespace dsp { namespace {\n' + math + "}}\n"
)
# Run the actual dispatch and hook scheduler with non-owning code and audio spans.
h = (
    Path("include/dsp/vm.hpp")
    .read_text()
    .replace(
        "friend class Rack;",
        """
    friend struct PoolTrial;
    VM(const Program &pr, Sample *out):p(pr),valid(true),hz(48000) {
        hooks.fill(-1);
        hooks[int(Hook::Sample)]=0;
        mem[Output]={out,32};
    }
    std::span<const Instruction> fetch;
    friend class Rack;""",
    )
)
h = h.replace("std::array<std::vector<Sample>,", "std::array<std::span<Sample>,")
(out / "dsp/vm.hpp").write_text(h)
vm = Path("src/vm.cpp").read_text()


def part(start, end):
    return vm[vm.index(start) : vm.index(end, vm.index(start))]


core = (
    part("namespace {", "void VM::refresh")
    + part("View VM::buffer", "void VM::preserve")
    + part("double VM::value", "bool VM::process")
)
assert core.count("p.code") == 3
(out / "dispatch.inc").write_text(
    "namespace dsp {\n" + core.replace("p.code", "fetch") + "}\n"
)

score = Path("spread/spread.hpp").read_text()
i = score.index("        auto fm = dsp::native(7)->group;")
j = score.index("    }\n};\n\nstruct Bank", i)
(out / "score.hpp").write_text(
    score[:i] + "        invoke35(op,env,v.down(),sum);\n" + score[j:]
)
