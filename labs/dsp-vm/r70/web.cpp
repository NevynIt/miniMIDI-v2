#include "snapshot.hpp"
#include <emscripten/emscripten.h>

namespace {
r70::Patch plan;
const char *report(r70::Result result) {
    static char buffer[512];
    return r70::describe(plan, result, buffer, sizeof buffer) ? buffer : "{}";
}
} // namespace

extern "C" {
EMSCRIPTEN_KEEPALIVE const char *configure(unsigned p, unsigned a, unsigned g, unsigned layout) {
    return report(plan.reset({p, a, g, layout}) ? r70::Ok : r70::Invalid);
}
EMSCRIPTEN_KEEPALIVE const char *choose(unsigned id, unsigned old) {
    return report(plan.select(id, old));
}
EMSCRIPTEN_KEEPALIVE const char *release(unsigned ticket, unsigned ok) {
    return report(plan.released(ticket, ok == 1));
}
EMSCRIPTEN_KEEPALIVE const char *enable(unsigned ticket, unsigned ok, unsigned frames,
                                        unsigned transactions) {
    return report(plan.arm(ticket, ok == 1, frames, transactions));
}
}
