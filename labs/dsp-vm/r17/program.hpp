#pragma once
#include "loader.hpp"
namespace r17 {
// k is the input slot. The R16 ring exposes it to the mix three slots later.
enum Run { Base, Relocated, Relative, RelativeB, Bright, Swap, Seam, Miss, Reject, End };
struct Program {
    unsigned mode = 0, changes = 0, refused = 0, first = 0, last = 0;
    bool ok = true;
    bool begin(unsigned n) {
        *this = {};
        mode = n;
        bank.clear();
        bank.dial = (mode == Bright || mode == Swap || mode == Miss || mode == Reject) ? 96 : 0;
        unsigned dst = mode == Relocated || mode == RelativeB;
        unsigned file = mode == Relocated                                           ? WireFM
                        : (mode == Relative || mode == RelativeB || mode == Bright) ? Mist
                                                                                    : Glass;
        return n < End && bank.stage(file, dst) == Ok && bank.select(dst) == Ok;
    }
    void tick(unsigned k) {
        if (mode < Swap)
            return;
        // A missed read never becomes a late commit. Redo only on an explicit cue.
        if (mode == Reject) {
            if (k == 1188)
                refused += bank.stage(M0, 1) == Target;
            if (k == 1189)
                refused += bank.stage(Hard, 1) == ABI;
            if (k == 1190)
                refused += bank.stage(WireFM, 1, 3) == Short;
            if (k == 1191)
                refused += bank.stage(Glass, 1) == Fixed;
            if (k == 1192)
                refused += bank.stage(WireFM, 0) == Occupied;
            if (k == 1193) {
                std::memcpy(bank.scratch, card[Mist], Page);
                bank.scratch[72] ^= 1;
                refused += bank.load(bank.scratch, Page, 1) == Integrity;
            }
            return;
        }
        if (k == (mode == Miss ? 1201u : 1188u))
            ok &= bank.stage(WireFM, 1) == Ok;
        if (k == 1200 || (mode != Miss && (k == 1410 || k == 1900 || k == 2520))) {
            const unsigned dst = 1 - bank.active;
            if (bank.select(dst) != Ok) {
                ++refused;
                return;
            }
            if (!changes++)
                first = k;
            last = k;
        }
        if (k == 1888 && mode != Miss)
            ok &= bank.stage(Mist, 1) == Ok;
    }
};
} // namespace r17
