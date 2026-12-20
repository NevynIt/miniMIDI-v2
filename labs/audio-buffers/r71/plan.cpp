// The native executable emits the exact queues that the firmware gives DMA.
#include "pair.hpp"
#include <cassert>
#include <cstdio>
using namespace rot;
int main(int argc, char **argv) {
    Setup s;
    if (argc != 2 || !s.parse(argv[1]))
        return 2;
    for (unsigned b = 0; b < 3; ++b) {
        Flight f;
        s.prepare(b, f);
        if (s.watch == b) {
            assert(!s.count(b) && !s.numbered(b) && !s.skip(b));
            for (auto p : f.pulses)
                assert(!p);
        }
        uint32_t meta[] = {b, s.count(b), s.numbered(b), s.skip(b), b == A};
        if (fwrite(meta, sizeof meta, 1, stdout) != 1 || fwrite(f.pulses, sizeof f.pulses, 1, stdout) != 1)
            return 1;
    }
}
