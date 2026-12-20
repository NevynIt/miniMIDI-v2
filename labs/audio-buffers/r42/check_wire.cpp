#include <initializer_list>
#include "wire.hpp"
#include <cassert>
#include <cstdio>
using namespace update42;
int main() {
    for (unsigned len : {518u, MaxBytes}) {
        uint8_t input[MaxBytes]{}, output[MaxBytes]{};
        for (unsigned i = 0; i < len; i++)
            input[i] = i * 127;
        seal(input, len);
        uint32_t wire[MaxWords];
        for (auto f : {Fault::None, Fault::Lost, Fault::Duplicate, Fault::Corrupt, Fault::Clock}) {
            unsigned w = inject(wire, encode(wire, B, Data, input, len), f);
            auto err = decode(wire, w, B, Data, output, len);
            if (f == Fault::None)
                assert(!err && !memcmp(input, output, len));
            else
                assert(err);
            assert(decode(wire, w, C, Data, output, len));
            printf("%u %u %s\n", len, w, err ? err : "OK");
        }
        unsigned w = encode(wire, B, Data, input, len);
        for (unsigned n = 0; n < w; n++)
            assert(decode(wire, n, B, Data, output, len));
        for (unsigned n = 0; n < w; n++) {
            wire[n] ^= 1;
            assert(decode(wire, w, B, Data, output, len));
            wire[n] ^= 1;
        }
        receipt(wire, C, 42, w, B, 1, "SEEN");
        assert(!strcmp(readReceipt(wire, C, output, 42, B), "SEEN"));
        assert(!readReceipt(wire, B, output, 42, B) && !readReceipt(wire, C, output, 43, B));
        assert(!readReceipt(wire, C, output, 42, C));
        for (unsigned bit = 0; bit < ReceiptWords * 32; bit++) {
            wire[bit / 32] ^= 1u << (bit % 32);
            assert(!readReceipt(wire, C, output, 42, B));
            wire[bit / 32] ^= 1u << (bit % 32);
        }
        // Every padding byte matters, including the single spare byte on a sector.
        const unsigned last = (w - Words) * 4 + 8;
        auto raw = reinterpret_cast<uint8_t *>(wire);
        encode(wire, B, Data, input, len);
        for (unsigned j = len - (w / Words - 1) * PerFrame; j < PerFrame; ++j) {
            raw[last + j] = 1;
            assert(!strcmp(decode(wire, w, B, Data, output, len), "PADDING"));
            raw[last + j] = 0;
        }
    }
}
