// Offline link fixture. Different C++ namespace from the resident Studio VM.
// Caller owns the park / resume protocol. No change requests in the mixer.
#include "pool.hpp"
#include "workspace.hpp"
using namespace r35;
alignas(1024) uint8_t r35::arena[Pages * Page];
namespace {
Pool bank35;
alignas(dsp::PoolTrial) uint8_t scratch35[sizeof(dsp::PoolTrial)];
const Binding *active35;
} // namespace
extern "C" unsigned install35(const uint8_t *base, const Directory *d, unsigned checksum) {
    auto r = bank35.open(base, d, checksum, true);
    if (r == Ok)
        new (scratch35) dsp::PoolTrial{};
    return r;
}
extern "C" unsigned setup35(unsigned roots, unsigned root) {
    if ((root != 0 && root != 4) || (roots && !(roots & (1u << root))))
        return BadRequest;
    auto r = bank35.select(roots);
    if (r == Ok)
        active35 = roots ? &bank35.bound[root] : nullptr;
    return r;
}
extern "C" bool ready35() { return active35 != nullptr; }
extern "C" void mixer35(Word35 *op, unsigned &env, bool down, int32_t *sum) {
    active35->call(op, env, down, sum, scratch35);
}
