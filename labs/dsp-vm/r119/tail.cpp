#include "tail.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
using namespace r119;
static Hit hit;
int main() {
    puts("kit_id,tuning_q7,velocity,delta_first_frame,flash_last_frame,full_last_frame,delta_peak,restored_"
         "crc32,drop_crc32");
    for (unsigned id = 0; id < 8; id++)
        for (unsigned tune = 0; tune < 8; tune++)
            for (unsigned v : {32, 64, 96, 127}) {
                assert(hit.render(id, v, tune));
                const auto &pcm = hit.mono;
                unsigned first = hit.frames, shortEnd = 0, longEnd = 0, peak = 0;
                for (unsigned i = 0; i < hit.frames; i++) {
                    auto d = unsigned(std::abs(int(pcm[Hit::Extra][i])));
                    if (d && i < first)
                        first = i;
                    if (d > peak)
                        peak = d;
                    if (pcm[Hit::Flash][i])
                        shortEnd = i;
                    if (pcm[Hit::Original][i])
                        longEnd = i;
                    assert(pcm[Hit::Restored][i] == pcm[Hit::Original][i]);
                }
                assert(peak > 0 && longEnd > shortEnd && shortEnd > 47 && first > 47);
                auto crc = [&](unsigned i) {
                    return mmb1::crc32(reinterpret_cast<const uint8_t *>(pcm[i]), sizeof pcm[i]);
                };
                printf("%u,%u,%u,%u,%u,%u,%u,%08x,%08x\n", id, mmb1::tuning_q7[tune], v, first, shortEnd,
                       longEnd, peak, crc(Hit::Restored), crc(Hit::Flash));
                if (id == 7 && tune == 5 && v == 96) {
                    FILE *f = fopen("build-r119/hit.pcm", "wb");
                    assert(f && fwrite(&pcm, 1, sizeof pcm, f) == sizeof pcm && !fclose(f));
                }
            }
}
