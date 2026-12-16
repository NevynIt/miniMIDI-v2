#include "dsp/vm.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
using namespace dsp;
int main(int argc, char **argv) {
  if (argc < 3) {
    std::cerr << "cli assemble|disasm|render source.dsp|program.dvm [output] [CC value]\n";
    return 2;
  }
  std::string cmd = argv[1];
  std::ifstream src(argv[2], std::ios::binary);
  if (!src) {
    std::cerr << "Cannot open input\n";
    return 1;
  }
  std::string data{std::istreambuf_iterator<char>(src), {}};
  auto result =
      data.starts_with("DVM1") ? load((const uint8_t *)data.data(), data.size()) : assemble(data);
  if (!result) {
    std::cerr << result.error << "\n";
    return 1;
  }
  auto &p = result.program;
  if (cmd == "disasm") {
    std::cout << disassemble(p);
    return 0;
  }
  if (argc < 4 || (cmd != "assemble" && cmd != "render"))
    return 2;
  std::ofstream out(argv[3], std::ios::binary);
  if (!out)
    return 1;
  if (cmd == "assemble") {
    auto bytes = save(p);
    out.write((char *)bytes.data(), bytes.size());
  } else {
    int channels = p.outputs;
    VM vm(std::move(p));
    if (argc == 6 && !vm.midi(std::atoi(argv[4]), std::atoi(argv[5]))) {
      std::cerr << "CC unmapped\n";
      return 1;
    }
    constexpr int length = 96000;
    int size = length * channels * 2;
    auto write = [&](uint32_t v, int n = 4) {
      while (n--) {
        out.put(char(v));
        v >>= 8;
      }
    };
    out << "RIFF";
    write(size + 36);
    out << "WAVEfmt ";
    write(16);
    write(1, 2);
    write(channels, 2);
    write(48000);
    write(96000 * channels);
    write(2 * channels, 2);
    write(16, 2);
    out << "data";
    write(size);
    float audio[Channels][128]{}, input[128]{};
    float *outs[Channels];
    const float *ins[Channels];
    for (int j = 0; j < Channels; j++) {
      outs[j] = audio[j];
      ins[j] = input;
    }
    for (int pos = 0; pos < length; pos += 128) {
      for (int n = 0; n < 128; n++)
        input[n] = float(0.5 * std::sin((pos + n) * 6.283185307179586 * 220 / 48000));
      if (!vm.process(ins, outs, 128,
                      pos == 0       ? Hook::Attack
                      : pos == 72064 ? Hook::Release
                                     : Hook::Count)) {
        std::cerr << reason(vm.trace().fault) << " at PC " << vm.trace().pc << "\n";
        return 1;
      }
      for (int n = 0; n < 128; n++)
        for (int j = 0; j < channels; j++)
          write(int(std::round(audio[j][n] * 32767)), 2);
    }
  }
  out.close();
  return out ? 0 : 1;
}
