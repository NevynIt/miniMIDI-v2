#include "dsp/program.hpp"
namespace dsp {
// Extend this list with a stable numeric ID, a name, a bounded function and its work charge.
static constexpr Native kernels[] = {
    {1, "fold", [](Sample x, Sample y) { return sub(encode(1), scale(y, x < 0 ? sub(0, x) : x)); },
     4},
    {2, "drive", [](Sample x, Sample y) { return clip(add(x, scale(x, y))); }, 3},
    {3, "ring", [](Sample x, Sample y) { return scale(x, y); }, 1}};
const Native *native(unsigned id) {
  for (auto &k : kernels)
    if (k.id == id)
      return &k;
  return nullptr;
}
} // namespace dsp
