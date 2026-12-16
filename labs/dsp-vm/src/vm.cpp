#include "dsp/vm.hpp"
#include <cstring>

namespace dsp {
const char *reason(Fault e) {
  switch (e) {
  case Fault::None:
    return "";
  case Fault::Limit:
    return "Execution budget exhausted";
  case Fault::Address:
    return "Buffer bounds or write protection";
  case Fault::Stack:
    return "Call stack full";
  case Fault::PC:
    return "Fell off the end of code";
  case Fault::Numeric:
    return "Non-finite signal or invalid arithmetic";
  default:
    return "Invalid block layout";
  }
}
VM::VM(Program program, unsigned rate)
    : p(std::move(program)), hz(std::clamp(rate, 8000u, 384000u)) {
  if (!validate(p).empty()) {
    p = Program{};
    p.outputs = 0;
    fail(Fault::Layout);
    return;
  }
  const char *names[] = {"setup", "attack", "release", "stop", "block", "sample"};
  for (int i = 0; i < int(Hook::Count); i++)
    hooks[i] = p.entry(names[i]);
  for (int i = 0; i < RegCount; i++) {
    auto &r = p.regs[i];
    if (r.kind == "param")
      control(i, r.initial);
    else if (r.kind == "index")
      s.r[i] = Word(r.initial);
    else
      s.r[i] = toWord(encode(r.initial));
  }
  s.indirect.fill(255);
  for (int i = 0; i < Buffers; i++) {
    mem[i] = p.buffers[i].table;
    mem[i].resize(p.buffers[i].size);
  }
  for (int i = 0; i < p.inputs; i++)
    mem[Input + i].resize(Frames);
  for (int i = 0; i < p.outputs; i++)
    mem[Output + i].resize(Frames);
  for (auto i : p.code)
    if (i.op == Op::native)
      kernels[i.a] = native(i.a);
}
View VM::buffer(int i) {
  if (i < 0 || i >= int(mem.size()))
    return {};
  auto &m = mem[i];
  return {m.data(), unsigned(i < Buffers ? m.size() : std::min(size_t(frames), m.size())),
          i >= Output || (i < Buffers && p.buffers[i].table.empty())};
}
void VM::preserve(const VM &old) {
  if (hz != old.hz)
    return;
  for (int i = 0; i < RegCount; i++) {
    auto &r = p.regs[i];
    if (r.name.empty() || r.kind == "meter")
      continue;
    for (int j = 0; j < RegCount; j++) {
      auto &prev = old.p.regs[j];
      if (r.name == prev.name && r.kind == prev.kind && r.low == prev.low && r.high == prev.high &&
          r.unit == prev.unit)
        s.r[i] = old.s.r[j];
    }
  }
  for (int i = 0; i < Buffers; i++) {
    auto &b = p.buffers[i];
    if (!b.size || !b.table.empty())
      continue;
    for (int j = 0; j < Buffers; j++) {
      auto &prev = old.p.buffers[j];
      if (b.name == prev.name && b.size == prev.size && prev.table.empty())
        std::copy(old.mem[j].begin(), old.mem[j].end(), mem[i].begin());
    }
  }
}
bool VM::control(int reg, double v) {
  if (reg < 0 || reg >= RegCount || !std::isfinite(v))
    return false;
  auto &r = p.regs[reg];
  if (r.kind != "param")
    return false;
  s.r[reg] = toWord(encode(std::clamp((v - r.low) / (r.high - r.low), 0., 1.)));
  return true;
}
bool VM::midi(unsigned cc, unsigned v) {
  if (cc > 127 || v > 127)
    return false;
  bool ok = false;
  for (int j = 0; j < RegCount; j++)
    if (p.regs[j].cc == int(cc)) {
      s.r[j] = toWord(encode(v / 127.));
      ok = true;
    }
  return ok;
}
double VM::value(int i) const {
  if (i < 0 || i > Out)
    return 0;
  auto v = decode(fromWord(s.r[i]));
  if (i >= RegCount)
    return v;
  auto &r = p.regs[i];
  if (r.kind == "index")
    return uint32_t(s.r[i]);
  return r.low + v * (r.high - r.low);
}
void VM::begin(int n, Hook e) {
  t = {};
  event = e;
  if (p.code.empty() || n < 1 || n > Frames) {
    fail(Fault::Layout);
    return;
  }
  frames = n;
  for (int i = 0; i < p.outputs; i++)
    std::fill_n(mem[Output + i].data(), n, Sample{});
  // Start the first available hook. Missing hooks incur no dispatch.
  if (s.fresh && hooks[0] >= 0) {
    t.pc = hooks[0];
    s.r[X] = s.r[Y] = s.r[Out] = 0;
  } else
    schedule();
  s.fresh = false;
}
void VM::schedule() {
  auto start = [&](Hook h) {
    int pc = hooks[int(h)];
    if (pc < 0)
      return false;
    t.pc = pc;
    t.hook = h;
    s.r[X] = s.r[Y] = s.r[Out] = 0;
    return true;
  };
  if (t.hook == Hook::Setup && event >= Hook::Attack && event <= Hook::Stop && start(event))
    return;
  if (t.hook < Hook::Block && start(Hook::Block))
    return;
  if (t.hook == Hook::Sample)
    t.frame++;
  if (t.frame < frames && start(Hook::Sample))
    return;
  t.pc = -1;
}
bool VM::charge(unsigned n) {
  if (n > unsigned(2048 + frames * 512) - t.cost) {
    fail(Fault::Limit);
    return false;
  }
  t.cost += n;
  return true;
}
// RBJ low-pass from miniMIDI dsp/iir.cpp. Normalize coefficients at control rate.
// Fixed kernels store coefficients in Q3.(width-3), histories in Q1.(width-1).
static void coefficients(Word *k, double freq, double q, unsigned rate) {
  double w = 6.283185307179586 * std::clamp(freq / rate, 0.0001, 0.49);
  double cs = std::cos(w), alpha = std::sin(w) / (2 * std::clamp(q, 0.1, 20.));
  double coeffs[] = {(1 - cs) / 2, 1 - cs, (1 - cs) / 2, -2 * cs, 1 - alpha};
  for (int i = 0; i < 5; i++)
    k[i] = toWord(encode(coeffs[i] / (1 + alpha) / (DSP_FIXED ? 4 : 1)));
}
static Sample biquad(Sample x, Word *h, const Word *k) {
  auto at = [&](int i) { return fromWord(k[i]); };
  auto old = [&](int i) { return fromWord(h[i]); };
#if DSP_FIXED
  // Drop two guard bits before accumulation so five products fit the widened type.
  auto prod = [](Sample a, Sample b) { return (Wide(a) * b) >> 2; };
  Wide sum = prod(x, at(0)) + prod(old(0), at(1)) + prod(old(1), at(2)) - prod(old(2), at(3)) -
             prod(old(3), at(4));
  Sample y = saturate((sum + (one >> 5)) >> (Coefficient::frac_bits - 2));
#else
  Sample y = x * at(0) + old(0) * at(1) + old(1) * at(2) - old(2) * at(3) - old(3) * at(4);
#endif
  h[1] = h[0];
  h[0] = toWord(x);
  h[3] = h[2];
  h[2] = toWord(y);
  return y;
}
bool VM::step() {
  if (!running())
    return false;
  if (size_t(t.pc) >= p.code.size()) {
    fail(Fault::PC);
    return false;
  }
  if (!charge(1))
    return false;
  auto ins = p.code[t.pc];
  int a = ins.a, b = ins.b, c = ins.c, next = t.pc + 1;
  auto &r = s.r;
  auto word = [&](int arg) { return arg < Constants ? r[arg] : p.literals[arg - Constants]; };
  auto val = [&](int arg) { return fromWord(word(arg)); };
  auto put = [&](int reg, Sample v) {
    if (!std::isfinite(v))
      fail(Fault::Numeric);
    else
      r[reg] = toWord(v);
  };
  t.steps++;
  switch (ins.op) {
  case Op::mov:
  case Op::lit:
    r[a] = word(b);
    break;
  case Op::add:
    put(a, add(val(a), val(b)));
    break;
  case Op::sub:
    put(a, sub(val(a), val(b)));
    break;
  case Op::mul:
    put(a, scale(val(a), val(b)));
    break;
  case Op::mulcarry: {
#if DSP_FIXED
    // Feed discarded low bits back into the next multiply. A slowly decaying
    // envelope would otherwise stick once the decrement rounds to zero.
    Wide product = Wide(val(a)) * val(b) + Wide(r[c] & (one - 1));
    put(a, saturate(product >> Level::frac_bits));
    r[c] = Word(product) & (one - 1);
#else
    put(a, scale(val(a), val(b)));
    r[c] = 0;
#endif
    break;
  }
  case Op::abs:
    put(a, val(a) < 0 ? sub(0, val(a)) : val(a));
    break;
  case Op::clip:
    put(a, clip(val(a)));
    break;
  case Op::iadd:
    r[a] = uint32_t(r[a] + word(b));
    break;
  case Op::isub:
    r[a] = uint32_t(r[a] - word(b));
    break;
  case Op::imul:
    r[a] = uint32_t(r[a] * word(b));
    break;
  case Op::shl:
    r[a] = uint32_t(r[a]) << (word(b) & 31);
    break;
  case Op::shr:
    r[a] = uint32_t(r[a]) >> (word(b) & 31);
    break;
  case Op::band:
    r[a] = uint32_t(r[a] & word(b));
    break;
  case Op::inc:
    r[a] = uint32_t(r[a] + 1);
    break;
  case Op::dec:
    r[a] = uint32_t(r[a] - 1);
    break;
  case Op::wrap:
    if (!uint32_t(word(b)))
      fail(Fault::Numeric);
    else
      r[a] = uint32_t(r[a]) % uint32_t(word(b));
    break;
  case Op::jmp:
    next = target(ins);
    break;
  case Op::jz:
    if (!r[a])
      next = target(ins);
    break;
  case Op::jnz:
    if (r[a])
      next = target(ins);
    break;
  case Op::call:
    if (t.depth == int(stack.size()))
      fail(Fault::Stack);
    else {
      stack[t.depth++] = next;
      next = target(ins);
    }
    break;
  case Op::ret:
    if (!t.depth) {
      schedule();
      return running();
    }
    next = stack[--t.depth];
    break;
  case Op::sel:
    s.indirect[a] = b;
    break;
  case Op::lkp_arr:
  case Op::store:
  case Op::lookup:
  case Op::interp: {
    int base = s.indirect[a];
    Word idx = word(b);
    if (base >= Constants) {
      if (base >= Constants + RegCount || idx >= Word(RegCount - (base - Constants)) ||
          ins.op == Op::lookup || ins.op == Op::interp) {
        fail(Fault::Address);
        break;
      }
      auto &cell = r[base - Constants + idx];
      if (ins.op == Op::store) {
        if (p.regs[base - Constants + idx].kind == "param")
          fail(Fault::Address);
        else
          cell = r[Out];
      } else
        r[Out] = cell;
      break;
    }
    auto view = buffer(base);
    if (!view.size) {
      fail(Fault::Address);
      break;
    }
    if (ins.op == Op::lookup || ins.op == Op::interp) {
      uint64_t phase = uint64_t(Phase(idx)) * view.size;
      unsigned k = phase >> DSP_PHASE_BITS;
      Sample v = view.data[k];
      if (ins.op == Op::interp) {
        Sample other = view.data[(k + 1) % view.size];
#if DSP_FIXED
        auto frac = uint32_t(Phase(phase));
        v = Sample(v + (((int64_t(other) - v) * int64_t(frac >> 1)) >> (DSP_PHASE_BITS - 1)));
#else
        v += (other - v) * Sample(Phase(phase)) / Sample(cycle);
#endif
      }
      put(Out, v);
    } else if (idx >= view.size || (ins.op == Op::store && !view.writable))
      fail(Fault::Address);
    else if (ins.op == Op::store) {
      if (std::isfinite(val(Out)))
        view.data[idx] = val(Out);
      else
        fail(Fault::Numeric);
    } else
      put(Out, view.data[idx]);
    break;
  }
  case Op::read:
    put(a, mem[Input + b][t.frame]);
    break;
  case Op::write:
    if (!std::isfinite(val(b)))
      fail(Fault::Numeric);
    else
      mem[Output + a][t.frame] = val(b);
    break;
  case Op::sample:
    put(a, sine(Phase(r[b])));
    break;
  case Op::adv:
    r[a] = advance(Phase(r[a]), Phase(word(b)));
    break;
  case Op::next: {
    auto phase = Phase(r[b]);
    auto step = Phase(word(c));
    put(a, sine(phase));
    r[b] = advance(phase, step);
    break;
  }
  case Op::tune: {
    double freq = value(b);
    if (!std::isfinite(freq))
      fail(Fault::Numeric);
    else
      r[a] = increment(freq, hz);
    break;
  }
  case Op::noise: {
    uint32_t z = r[b];
    if (!z)
      z = 1;
    z ^= z << 13;
    z ^= z >> 17;
    z ^= z << 5;
    r[b] = z;
#if DSP_FIXED
    put(a, fromWord(z));
#else
    put(a, Sample(z) / 2147483648. - 1.);
#endif
    break;
  }
  case Op::native: {
    auto k = kernels[a];
    if (charge(k->cost))
      put(b, k->run(val(b), val(c)));
    break;
  }
  case Op::coeff:
    if (!std::isfinite(value(b)) || !std::isfinite(val(c)))
      fail(Fault::Numeric);
    else if (charge(80))
      coefficients(&r[a], value(b), decode(val(c)), hz);
    break;
  case Op::filter:
    put(a, biquad(val(a), &r[b], &r[c]));
    break;
  case Op::clear:
  case Op::copy:
  case Op::mix:
  case Op::gain:
  case Op::biquad: {
    View dst = buffer(a), src{};
    if (ins.op == Op::copy || ins.op == Op::mix) {
      src = buffer(b);
      if (src.size < dst.size) {
        fail(Fault::Address);
        break;
      }
    }
    if (!charge(dst.size * (ins.op == Op::biquad ? 6 : 1)))
      break;
    for (unsigned j = 0; j < dst.size; j++) {
      auto &v = dst.data[j];
      switch (ins.op) {
      case Op::clear:
        v = 0;
        break;
      case Op::copy:
        v = src.data[j];
        break;
      case Op::mix:
        v = add(v, src.data[j]);
        break;
      case Op::gain:
        v = scale(v, val(b));
        break;
      default:
        v = biquad(v, &r[b], &r[c]);
        break;
      }
      if (!std::isfinite(v)) {
        fail(Fault::Numeric);
        break;
      }
    }
    break;
  }
  case Op::frame:
    r[a] = t.frame;
    break;
  case Op::size:
    r[a] = frames;
    break;
  default:
    fail(Fault::PC);
    break;
  }
  if (t.fault == Fault::None) {
    if (size_t(next) >= p.code.size())
      fail(Fault::PC);
    else
      t.pc = next;
  }
  return running();
}
bool VM::run(int breakpoint) {
  while (running() && t.pc != breakpoint)
    step();
  if (t.fault != Fault::None) {
    fallback();
    return false;
  }
  return true;
}
void VM::fallback() {
  for (int i = 0; i < p.outputs; i++) {
    auto dst = mem[Output + i].begin();
    if (p.inputs)
      std::copy_n(mem[Input + i % p.inputs].begin(), frames, dst);
    else
      std::fill_n(dst, frames, Sample{});
  }
}
bool VM::process(const float *const *input, float *const *output, int n, Hook e) {
  begin(n, e);
  if (t.fault != Fault::None)
    return false;
  for (int i = 0; i < p.inputs; i++)
    for (int j = 0; j < n; j++) {
      float x = input && input[i] ? input[i][j] : 0;
      mem[Input + i][j] = encode(std::isfinite(x) ? std::clamp(x, -1.f, 1.f) : 0.f);
    }
  bool ok = run();
  if (output)
    for (int i = 0; i < p.outputs; i++)
      if (output[i])
        for (int j = 0; j < n; j++)
          output[i][j] = float(decode(clip(mem[Output + i][j])));
  return ok;
}
// Host-only snapshots at block boundaries. Inputs and timed events travel separately.
std::vector<uint8_t> VM::snapshot() const {
  std::vector<uint8_t> bytes;
  snapshot(bytes);
  return bytes;
}
void VM::snapshot(std::vector<uint8_t> &bytes) const {
  bytes.clear();
  auto append = [&](const void *src, size_t size) {
    if (!size)
      return;
    size_t n = bytes.size();
    bytes.resize(n + size);
    std::memcpy(bytes.data() + n, src, size);
  };
  append(s.r.data(), sizeof(s.r));
  append(s.indirect.data(), sizeof(s.indirect));
  bytes.push_back(s.fresh);
  for (int i = 0; i < Buffers; i++)
    if (p.buffers[i].table.empty())
      append(mem[i].data(), mem[i].size() * sizeof(Sample));
}
bool VM::restore(std::span<const uint8_t> bytes) {
  if (bytes.size() != snapshot().size())
    return false;
  auto take = [&](void *dst, size_t length) {
    if (length)
      std::memcpy(dst, bytes.data(), length);
    bytes = bytes.subspan(length);
  };
  State tmp;
  take(tmp.r.data(), sizeof(tmp.r));
  take(tmp.indirect.data(), sizeof(tmp.indirect));
  tmp.fresh = bytes.front() != 0;
  bytes = bytes.subspan(1);
  for (size_t i = 0; i < bytes.size(); i += sizeof(Sample)) {
    Sample v;
    std::memcpy(&v, bytes.data() + i, sizeof(v));
    if (!std::isfinite(v))
      return false;
  }
  s = tmp;
  for (int i = 0; i < Buffers; i++)
    if (p.buffers[i].table.empty())
      take(mem[i].data(), mem[i].size() * sizeof(Sample));
  t = {};
  return true;
}
} // namespace dsp
