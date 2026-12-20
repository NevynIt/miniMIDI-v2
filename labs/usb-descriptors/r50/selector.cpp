// Expose the firmware decision to the live page without any hardware access.
#include "roles.hpp"
extern "C" int select_role(unsigned high, int normal, int watchdog) {
    return static_cast<int>(roles::choose(high, 16, normal != 0, watchdog != 0));
}

#if !defined(__wasm__)
#include <cassert>
#include <initializer_list>
int main() {
    using roles::Mode;
    static_assert(roles::choose(0, 0, true, false) == Mode::Recovery);
    for (unsigned high = 0; high <= 16; ++high) {
        for (int normal : {0, 1}) {
            assert(select_role(high, normal, 1) == 0);
            assert(select_role(high, normal, 0) == (high == 16 ? 1 : high == 0 && normal ? 2 : 0));
        }
    }
}
#endif
