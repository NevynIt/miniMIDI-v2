// Bind the actual Studio DSP assembly at build time on machines without a loader.
#include "../studio/fx.hpp"
#include <iostream>
#include <iterator>
namespace studio {
struct FxImage {
    static void write(const Fx &fx) {
        std::cout << "count=" << fx.count << ";\n";
        for (unsigned i = 0; i < fx.count; i++) {
            auto &s = fx.stages[i];
            unsigned id = 0;
            if (s.kernel)
                for (id = 1; id < 256 && dsp::native(id) != s.kernel; id++) {
                }
            if (id == 256)
                std::abort();
            std::cout << "stages[" << i << "]={dsp::native(" << id << "),{0," << int(s.words[1]) << "},"
                      << unsigned(s.cc) << ",Kind(" << unsigned(s.kind) << ")};\n";
        }
    }
};
} // namespace studio
int main() {
    std::string source(std::istreambuf_iterator<char>(std::cin), {});
    auto a = dsp::assemble(source);
    studio::Fx fx;
    if (!a || !fx.load(std::move(a.program)))
        return 1;
    studio::FxImage::write(fx);
}
