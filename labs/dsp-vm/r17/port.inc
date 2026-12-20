// Included in Studio after its desk, engine and R18 control declarations.
#include "r17/instrument.hpp"
namespace {
r17::Instrument nativeA;
uint32_t nativeRequest, nativeState;
void forgetNative() {
    nativeA.reset();
    studio::put(nativeRequest, 0);
    studio::put(nativeState, 0);
}
void nativeBoundary() {
    if (auto op = studio::get(nativeRequest)) {
        auto error = nativeA.command(op);
        auto active = r17::bank.active;
        uint32_t file = nativeA.enabled() ? r17::bank.slots[active].id + 1 : 0;
        studio::put(nativeState, (error << 8) | file);
        studio::put(nativeRequest, 0);
    }
}
} // namespace
namespace studio {
bool nativeCommand(const char *s, char *reply, unsigned limit) {
    auto state = get(nativeState);
    if (!strcmp(s, "edit on") && (get(nativeRequest) || (state & 255))) {
        snprintf(reply, limit, "ERR exit native first");
        return true;
    }
    if (strncmp(s, "native ", 7))
        return false;
    s += 7;
    if (!strcmp(s, "status")) {
        snprintf(reply, limit, "{\"active\":%u,\"error\":%u,\"pending\":%u}", unsigned(state & 255),
                 unsigned(state >> 8), unsigned(get(nativeRequest)));
        return true;
    }
    constexpr const char *names[] = {"", "on", "wire", "mist", "swap", "off", "m0", "hard"};
    unsigned n = 1;
    while (n < std::size(names) && strcmp(s, names[n]))
        ++n;
    if (n == std::size(names) || rehearsal || get(nativeRequest) || locked())
        snprintf(reply, limit, "ERR unknown or busy");
    else {
        put(nativeRequest, n);
        snprintf(reply, limit, "OK");
    }
    return true;
}
} // namespace studio
