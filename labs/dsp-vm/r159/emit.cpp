// Feed the production assembler into the small installed-instrument profile.
#include "dsp/program.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
using namespace dsp;
int main(int argc, char **argv) {
  for (int k = 1; k < argc; ++k) {
    std::ifstream f(argv[k]);
    std::ostringstream s;
    s << f.rdbuf();
    auto a = assemble(s.str());
    if (!a) {
      std::cerr << argv[k] << " " << a.error << "\n";
      return 1;
    }
    auto &p = a.program;
    int start = p.entry("sample");
    if (start < 0 || p.code.size() - start > 24 || p.literals.size() > 4)
      return 2;
    if (start && (start != 3 || p.code[0].op != Op::sel || p.code[0].a != 0 || p.code[0].b != 0 ||
                  p.code[1].op != Op::sel || p.code[1].a != 1 || p.code[1].b != 1 ||
                  p.code[2].op != Op::ret))
      return 3;
    std::cout << "{VM," << p.code.size() - start << ",{";
    for (auto w : p.literals)
      std::cout << "{" << (w & 255) << "," << ((w >> 8) & 255) << "," << ((w >> 16) & 255) << ","
                << (w >> 24) << "},";
    std::cout << "},{\n";
    for (size_t j = start; j < p.code.size(); ++j) {
      auto i = p.code[j];
      std::cout << "{" << unsigned(i.op) << "," << int(i.a) << "," << int(i.b) << "," << int(i.c)
                << "}, // " << specs[unsigned(i.op)].name << "\n";
    }
    std::cout << "}},\n";
  }
}
