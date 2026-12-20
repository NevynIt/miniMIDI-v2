#pragma once
#include "abi.hpp"
struct Phrase {
    Word35 op[21]{};
    unsigned env{};
    void reset() {
        *this = {};
        for (unsigned i = 0; i < 6; i++) {
            op[3 * i] = i * 123456789u;
            op[3 * i + 1] = 23409859u * (i + 1);
            op[3 * i + 2] = 4410 + i * 853;
        }
        op[18] = 9100;
    }
    bool gate(unsigned block) {
        op[5] = 5000 + (block * 37) % 12000;
        return block < 96;
    }
};
