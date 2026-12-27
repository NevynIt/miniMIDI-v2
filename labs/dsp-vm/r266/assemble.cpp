#include "dsp/program.hpp"
#include <iostream>
#include <iterator>
namespace dsp {
const Layout *layout(std::string_view) { return nullptr; }
const Native *native(unsigned) { return nullptr; }
} // namespace dsp
int main() {
  auto result =
      dsp::assemble(std::string(std::istreambuf_iterator<char>(std::cin), {}));
  if (!result) {
    std::cerr << result.error;
    return 1;
  }
  auto &p = result.program;
  std::cout << "{" << p.code.size() << "," << p.entry("sample") << ","
            << p.literals.size() << ",{";
  for (auto x : p.literals)
    std::cout << x << ",";
  std::cout << "},{\n";
  for (auto x : p.code)
    std::cout << "{" << int(x.op) << "," << int(x.a) << "," << int(x.b) << ","
              << int(x.c) << "},\n";
  std::cout << "}}\n";
}
