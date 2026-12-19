#include "stamps.hpp"
#include <cassert>
int main() {
    uint32_t frames[3][32][8]{};
    for (unsigned i = 0; i < 3; i++)
        for (unsigned k = 0; k < 32; k++) {
            auto p = frames[i][k];
            for (unsigned w = 0; w < 6; w++)
                p[w] = i * 1234 + k * 4567 + w;
            p[6] = 0xffff;
        }
    stamps::Codec code;
    code.prepare(frames);
    for (unsigned i = 0; i < 3; i++)
        for (unsigned k = 0; k < 32; k++) {
            auto p = frames[i][k];
            uint32_t crc = UINT32_MAX;
            for (unsigned n = 0; n < 7; n++) {
                crc ^= p[n];
                for (int j = 0; j < 32; j++)
                    crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
            }
            assert(code.checksum(i, 32 + k, p[4], p[5]) == ~crc);
            assert(code.checksum(i, k, p[4] + 1, p[5]) != ~crc);
        }
    stamps::Returns r{};
    r.receive(0, 8, stamps::none, 0);
    r.receive(8, 8, 0, 0x09903c50);
    r.receive(15, 8, 7, 0x08803c00);
    r.receive(264, 8, 0, 0x09903c50);
    r.receive(271, 8, 263, 0x08803c00);
    assert(r.good == 3 && r.stale == 1 && r.first_stale == 264 && r.max_delay == 264);
    assert(!r.playing && r.out_of_order == 1);
}
