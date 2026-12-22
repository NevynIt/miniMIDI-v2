#include "dsp/program.hpp"
namespace dsp {
namespace {
// Register layouts are shared by the assembler, loader, interpreter and
// debugger. The order here is part of the numeric kernel's ABI.
#define OP(n)                                                                  \
  {"op" #n "_phase", true, true}, {"op" #n "_step", true}, { "op" #n "_level" }
constexpr Field fmFields[] = {OP(1),
                              OP(2),
                              OP(3),
                              OP(4),
                              OP(5),
                              OP(6),
                              {"feedback"},
                              {"last", false, true},
                              {"prior", false, true}};
#undef OP
constexpr Field poleFields[] = {{"memory", false, true}, {"amount"}};
constexpr Field ampFields[] = {
    {"gain", false, true}, {"target"}, {"rise"}, {"fall"}};
constexpr Field midiFields[] = {{"status", true},  {"data1", true}, {"data2", true},
                                {"length", true},  {"port", true},  {"time", true},
                                {"channel", true}, {"voice", true}, {"original", true}};
static_assert(std::size(midiFields) == MidiFields);
constexpr Layout layouts[] = {{"fm6", fmFields},
                              {"fm2", {fmFields, 6}},
                              {"pole", poleFields},
                              {"vca", ampFields},
                              {"midi", midiFields}};

Sample wave(Phase p) {
  static constexpr uint32_t table[] = {
#include "fm.inc"
  };
  auto pair = table[p >> (DSP_PHASE_BITS - 8)];
  int a = int16_t(pair), d = int32_t(pair) >> 16;
  constexpr int frac = DSP_PHASE_BITS - 8;
  auto f = unsigned(p) & ((1u << frac) - 1);
#if DSP_FIXED && DSP_PRECISION == 16
  constexpr int weight = std::min(frac, DSP_FM_WEIGHT_BITS);
  constexpr int bias = DSP_FM_ROUND ? (1 << (weight - 1)) : 0;
  using Product = std::conditional_t<(weight > 15), int64_t, int32_t>;
  return Sample(a +
                ((Product(d) * int(f >> (frac - weight)) + bias) >> weight));
#elif DSP_FIXED
  return Sample(int64_t(a) * 65536 + ((int64_t(d) * f * 65536) >> frac));
#else
  return (Sample(a) + Sample(d) * (Sample(f) / Sample(1u << frac))) /
         Sample(32768);
#endif
}
Phase offset(Sample v) {
#if DSP_FIXED
  return Phase((uint32_t(v) << (32 - bits)) >> (32 - DSP_PHASE_BITS));
#else
  if (!std::isfinite(v))
    return 0;
  return Phase(int64_t(clip(v) * Sample(cycle * .5)));
#endif
}
// DX7 operator connections 1, 5 and 32. See docs/fm-pico.md for the routing
// reference.
template <int Algorithm> Sample voice(Sample, Word *r) {
  auto op = [&](int n, Sample mod) __attribute__((always_inline)) {
    Word *slot = r + (n - 1) * 3;
    auto p = Phase(slot[0]);
    slot[0] = advance(p, Phase(slot[1]));
    return scale(wave(advance(p, offset(mod))), fromWord(slot[2]));
  };
  if constexpr (Algorithm == 2) {
    return op(1, op(2, 0));
  } else {
    auto fb = scale(add(fromWord(r[19]), fromWord(r[20])), fromWord(r[18]));
    auto six = op(6, fb);
    r[20] = r[19];
    r[19] = toWord(six);
    auto five = op(5, Algorithm == 32 ? 0 : six);
    auto four = op(4, Algorithm == 1 ? five : 0);
    auto three = op(3, Algorithm == 32 ? 0 : four);
    auto two = op(2, 0);
    auto first = op(1, Algorithm == 32 ? 0 : two);
    if constexpr (Algorithm == 32)
      return add(add(add(add(add(first, two), three), four), five), six);
    if constexpr (Algorithm == 5)
      return add(add(first, three), five);
    return add(first, three);
  }
}
Sample pole(Sample in, Word *r) {
  auto memory = fromWord(r[0]);
  auto amount = std::clamp(fromWord(r[1]), Sample(0), encode(1));
#if DSP_FIXED
  // The difference between endpoints may need an extra bit.
  auto y =
      Sample(memory + (((Wide(in) - memory) * amount + one / 2) >> (bits - 1)));
#else
  auto y = memory + (in - memory) * amount;
#endif
  r[0] = toWord(y);
  return y;
}
Sample vca(Sample in, Word *r) {
  auto gain = fromWord(r[0]), target = fromWord(r[1]);
  if (target > gain)
    gain = std::min(target, add(gain, std::max(fromWord(r[2]), Sample(0))));
  else if (target < gain)
    gain = std::max(target, sub(gain, std::max(fromWord(r[3]), Sample(0))));
  r[0] = toWord(gain);
  return scale(in, gain);
}
const Native kernels[] = {
    {1, "fold",
     [](Sample x, Sample y) {
       return sub(encode(1), scale(y, x < 0 ? sub(0, x) : x));
     },
     4},
    {2, "drive", [](Sample x, Sample y) { return clip(add(x, scale(x, y))); },
     3},
    {3, "ring", [](Sample x, Sample y) { return scale(x, y); }, 1},
    {4, "fm1", nullptr, 49, voice<1>, &layouts[0]},
    {5, "fm5", nullptr, 48, voice<5>, &layouts[0]},
    {6, "fm32", nullptr, 45, voice<32>, &layouts[0]},
    {7, "fm2", nullptr, 15, voice<2>, &layouts[1]},
    {8, "pole", nullptr, 4, pole, &layouts[2]},
    {9, "vca", nullptr, 5, vca, &layouts[3]},
};
} // namespace
const Layout *layout(std::string_view name) {
  for (auto &l : layouts)
    if (l.name == name)
      return &l;
  return nullptr;
}
const Native *native(unsigned id) {
  for (auto &k : kernels)
    if (k.id == id)
      return &k;
  return nullptr;
}
} // namespace dsp
