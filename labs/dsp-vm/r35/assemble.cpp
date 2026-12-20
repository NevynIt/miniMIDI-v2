#include "dsp/program.hpp"
#include <cstdio>
#include <string>
int main() {
    for (auto algo : {"fm2", "fm1", "fm5", "fm32"}) {
        std::string name = algo;
        auto src = ".io 0 1\n.group ops r0 " + std::string(name == "fm2" ? "fm2" : "fm6") +
                   "\nsample:\n  native " + name + ", x, ops\n  write 0, x\n  ret\n";
        auto result = dsp::assemble(src);
        if (!result || result.program.code.size() != 3) {
            std::fprintf(stderr, "%s\n", result.error.c_str());
            return 1;
        }
        std::printf("extern \"C\" const dsp::Instruction patch_%s[]={", algo);
        for (auto i : result.program.code)
            std::printf("{dsp::Op::%s,%u,%u,%u},", dsp::specs[unsigned(i.op)].name, i.a, i.b, i.c);
        std::puts("};");
    }
}
