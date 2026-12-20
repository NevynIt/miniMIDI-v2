#include "phrase.hpp"
#include "dsp/program.hpp"
#include "../spread/spread.hpp"
#include <algorithm>
#include <cstdio>
int main(int argc, char **) {
    if (argc > 1) {
        spread::Voice voices[6]{};
        for (unsigned block = 0; block < 160; block++) {
            int32_t sum[32]{};
            for (unsigned i = 0; i < 6; i++)
                if (block >= i)
                    voices[i].play(
                        {uint16_t(i + 1 + (block >= 88 + i ? 0x8000 : 0)), uint8_t(60 + 3 * i), 96},
                        block >= 27 ? 46 : 52, sum);
            if (std::fwrite(sum, sizeof sum, 1, stdout) != 1)
                return 1;
        }
        return 0;
    }
    for (unsigned id : {7, 4, 5, 6}) {
        auto fm = dsp::native(id)->group;
        Phrase v;
        v.reset();
        for (unsigned k = 0; k < 160; k++) {
            bool down = v.gate(k);
            int32_t sum[32];
            for (auto &x : sum) {
                v.env = down ? std::min(2048u, v.env + 32) : v.env ? v.env - 1 : 0;
                x = (int(fm(0, v.op)) * int(v.env)) >> 11;
            }
            if (std::fwrite(sum, sizeof sum, 1, stdout) != 1 || std::fwrite(&v, sizeof v, 1, stdout) != 1)
                return 1;
        }
    }
}
