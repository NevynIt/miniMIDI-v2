#include "dsp/vm.hpp"
#include "engine.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>

// Run the complete production VM with identical register inputs.
int main() {
  using namespace mm159;
  for (auto sound : {Sound::Script, Sound::Hybrid, Sound::Cascade}) {
    bool fx = sound == Sound::Cascade;
    auto &p = *stock(sound);
    std::ifstream in(fx                       ? "r159/shade.dsp"
                     : sound == Sound::Hybrid ? "r16/pair.dsp"
                                              : "r16/results/script.dsp");
    std::ostringstream src;
    src << in.rdbuf();
    auto a = dsp::assemble(src.str());
    if (!a) {
      std::puts(a.error.c_str());
      return 2;
    }
    dsp::VM vm(std::move(a.program));
    auto &regs = const_cast<dsp::State &>(vm.state()).r;
    unsigned n = 0;
    for (unsigned key = 0; key < 128; key++) {
      State compact{};
      if (!fx)
        detail::attack(compact, p.voice, key);
      std::copy_n(compact.r, 21, regs.begin());
      for (int frames : {1, 31, 48, 127}) {
        unsigned knob = (key + frames) % 128;
        vm.begin(frames);
        if (fx) {
          regs[1] = dsp::toWord(dsp::midiLevel(knob));
          for (int i = 0; i < frames; i++)
            vm.buffer(dsp::Input).data[i] = int16_t((n + i) * 3511);
        } else
          regs[5] = knob * 133;
        assert(vm.run());
        for (int i = 0; i < frames; i++) {
          auto x = fx ? detail::process(compact, p.insert[1], vm.buffer(dsp::Input).data[i], knob)
                      : detail::synth(compact, p.voice, knob);
          assert(x == vm.buffer(dsp::Output).data[i]);
          n++;
        }
        assert(std::equal(compact.r, compact.r + 21, regs.begin()));
      }
    }
    std::printf("full VM vs %s %u samples + state exact\n", fx ? "Shade" : name(sound), n);
  }
}
