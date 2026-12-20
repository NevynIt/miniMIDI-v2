// Host only. Emit the real assembler's instructions, literals and labels.
// No text parser, lookup by name or per-voice dynamic allocation in the render.
#include "dsp/program.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
using namespace dsp;
int main() {
    static constexpr uint32_t packed[] = {
#include "fm.inc"
    };
    for (std::string name : {"pair", "script"}) {
        std::ostringstream text;
        if (name == "script") {
            for (int half : {0, 16}) {
                text << (half ? ".table delta b1" : ".table base b0");
                for (auto v : packed)
                    text << ' ' << std::setprecision(17) << int16_t(v >> half) / 32768.;
                text << '\n';
            }
        }
        std::ifstream input("r16/" + name + (name == "script" ? ".dsp.in" : ".dsp"));
        if (!input)
            return 2;
        text << input.rdbuf();
        auto a = assemble(text.str());
        if (!a) {
            std::cerr << name << " " << a.error << '\n';
            return 1;
        }
        const auto &p = a.program;
        std::ofstream("build-r16/" + name + ".dsp") << text.str();
        std::cout << "static constexpr Instruction " << name << "Ram[] = {";
        for (auto i : p.code)
            std::cout << "{Op::" << specs[unsigned(i.op)].name << ',' << int(i.a) << ',' << int(i.b)
                      << ',' << int(i.c) << "},";
        std::cout << "};\nstatic constexpr auto " << name << "Flash FLASH_DATA = std::to_array("
                  << name << "Ram);\n";
        std::cout << "static void " << name << "Init(Program &p) {\n";
        for (unsigned i = 0; i < RegCount; ++i)
            if (!p.regs[i].name.empty())
                std::cout << "p.regs[" << i << "]={\"" << p.regs[i].name << "\",\""
                          << p.regs[i].kind << "\",\"\"};\n";
        for (auto &l : p.labels)
            std::cout << "p.labels.push_back({\"" << l.name << "\"," << l.pc << "});\n";
        std::cout << "p.literals={";
        for (auto w : p.literals)
            std::cout << w << "u,";
        std::cout << "};\n";
        for (unsigned i = 0; i < Buffers; ++i)
            if (p.buffers[i].size) {
                std::cout << "p.buffers[" << i << "]={\"" << p.buffers[i].name << "\","
                          << p.buffers[i].size << ",Buffer::Private,{";
                for (auto w : p.buffers[i].table)
                    std::cout << w << ',';
                std::cout << "}};\n";
            }
        std::cout << "}\n";
        std::cerr << name << ' ' << p.code.size() << " instructions, " << p.literals.size()
                  << " literals\n";
    }
}
