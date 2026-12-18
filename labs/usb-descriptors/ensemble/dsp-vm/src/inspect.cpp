#include "dsp/rack.hpp"
#include <cstring>
namespace dsp {
// Same-build, block-boundary checkpoints. The input, ordered events and edits
// reconstruct every intermediate PC, including a stop within a subroutine.
namespace {
struct StateIO {
  std::vector<uint8_t> *out = nullptr;
  std::span<const uint8_t> in{};
  bool ok = true;
  template <class T> void span(T *ptr, size_t n) {
    if (!ok || !n)
      return;
    const size_t size = sizeof(T) * n;
    if (out) {
      size_t first = out->size();
      out->resize(first + size);
      std::memcpy(out->data() + first, ptr, size);
    } else if (in.size() >= size) {
      std::memcpy(ptr, in.data(), size);
      in = in.subspan(size);
    } else
      ok = false;
  }
  template <class T> void scalar(T &v) { span(&v, 1); }
  void flag(bool &v) {
    uint8_t b = v;
    scalar(b);
    if (!out)
      v = b != 0;
  }
  template <class T> void list(std::vector<T> &v, unsigned cap) {
    unsigned n = v.size();
    scalar(n);
    if (n > cap) {
      ok = false;
      return;
    }
    if (!out)
      v.resize(n);
    span(v.data(), n);
  }
};
} // namespace
void Rack::snapshot(std::vector<uint8_t> &out) const {
  out.clear();
  const_cast<Rack *>(this)->transfer(&out, {});
}
bool Rack::restore(std::span<const uint8_t> input) { return transfer(nullptr, input); }
bool Rack::transfer(std::vector<uint8_t> *out, std::span<const uint8_t> in) {
  StateIO io{out, in};
  io.scalar(clock);
  for (auto &i : instruments) {
    io.span(i.voices.data(), i.voices.size());
    io.list(i.held, 128);
    io.list(i.pedals, 32);
    if (!out)
      for (auto &v : i.voices)
        if (v.mode < 0 || v.mode > Voice::Tail || v.key < -1 || v.key > 127 || v.velocity < 0 ||
            v.velocity > 127)
          return false;
  }
  auto samples = [&](auto &v) {
    io.span(v.data(), v.size());
    if (!out)
      for (auto x : v)
        if (!std::isfinite(x))
          io.ok = false;
  };
  for (int b = 0; b < Buffers; b++)
    if (!streaming[b])
      samples(shared[b]);
  for (auto &p : parts) {
    auto &v = *p.vm;
    io.flag(p.disabled);
    io.flag(p.asleep);
    io.flag(v.s.fresh);
    io.flag(v.finished);
    io.scalar(v.actions);
    io.span(v.s.r.data(), v.s.r.size());
    io.span(v.s.indirect.data(), v.s.indirect.size());
    if (!out) {
      for (int r = 0; r < RegCount; r++) {
        if (v.p.regs[r].kind == "param") {
          auto x = fromWord(v.s.r[r]);
          if (!std::isfinite(x) || x < 0 || x > encode(1))
            return false;
          v.refresh(r);
        }
      }
      for (auto a : v.s.indirect)
        if (a >= Buffers + Channels * 2 && a < Constants)
          return false;
    }
    for (int b = 0; b < Buffers; b++)
      if (v.p.buffers[b].storage == Buffer::Private && v.p.buffers[b].table.empty())
        samples(v.mem[b]);
  }
  if (!out) {
    current = -1;
    phase = End;
  }
  return io.ok && io.in.empty();
}
bool Rack::edit(int part, int buffer, int at, double value, bool raw) {
  if (at < 0 || !std::isfinite(value) || part < -1 || part >= int(parts.size()))
    return false;
  if (buffer == 25 && part >= 0) {
    auto &list = parts[part].vm->outgoing;
    if (unsigned(at) >= list.count * 4 || value < 0 || value > 65535 || std::trunc(value) != value)
      return false;
    list.write(at, uint16_t(value));
    list.origins[at / 4].edit = steps;
    return true;
  }
  if (buffer >= 0) {
    View v{};
    if (part == -1) {
      if (buffer >= Buffers)
        return false;
      v = {shared[buffer].data(),
           streaming[buffer] ? unsigned(frames) : unsigned(shared[buffer].size()), true};
    } else
      v = parts[part].vm->buffer(buffer);
    if (!v.writable || unsigned(at) >= v.size || std::abs(value) > 1)
      return false;
    v.data[at] = encode(value);
    return true;
  }
  if (part < 0 || at > Out)
    return false;
  auto &vm = *parts[part].vm;
  if (at < RegCount && vm.p.regs[at].kind == "param")
    return vm.control(at, value);
  if (raw || (at < RegCount && vm.p.regs[at].kind == "index")) {
    if (value < 0 || value > UINT32_MAX || std::trunc(value) != value)
      return false;
    vm.s.r[at] = Word(value);
  } else {
    if (std::abs(value) > 1)
      return false;
    vm.s.r[at] = toWord(encode(value));
  }
  return true;
}
int Rack::destinations(Write (&spans)[9]) const {
  if (!active())
    return 0;
  auto &vm = *parts[current].vm;
  if (!vm.running())
    return 0;
  auto ins = vm.p.code[vm.t.pc];
  int args[] = {ins.a, ins.b, ins.c}, k = 0;
  auto reg = [&](int r, int n = 1) { spans[k++] = {current, -1, r, n}; };
  auto buf = [&](int b, int first, int n) {
    bool global = b < Buffers && vm.p.buffers[b].storage != Buffer::Private;
    spans[k++] = {global ? -1 : current, b, first, n};
  };
  for (int i = 0; i < 3; i++)
    if (int n = writes(ins.op, i))
      reg(args[i], n);
  switch (ins.op) {
  case Op::mpoke: {
    auto idx = ins.a < Constants ? vm.s.r[ins.a] : vm.p.literals[ins.a - Constants];
    if (idx < vm.outgoing.count * 4)
      buf(25, int(idx), 1);
    break;
  }
  case Op::emit:
    if (vm.outgoing.count < vm.outgoing.capacity())
      buf(25, int(vm.outgoing.count * 4), 4);
    break;
  case Op::native: {
    auto bank = native(ins.a)->bank;
    if (bank) {
      int id = ins.c;
      for (auto &field : bank->fields) {
        if (field.written)
          reg(id);
        ++id;
      }
    }
    break;
  }
  case Op::store: {
    int base = vm.s.indirect[ins.a];
    auto idx = ins.b < Constants ? vm.s.r[ins.b] : vm.p.literals[ins.b - Constants];
    if (base >= Constants && base < Constants + RegCount &&
        idx < Word(RegCount - (base - Constants)))
      reg(base - Constants + int(idx));
    else if (base < Constants && idx < vm.buffer(base).size)
      buf(base, int(idx), 1);
    break;
  }
  case Op::lkp_arr:
  case Op::lookup:
  case Op::interp:
    reg(Out);
    break;
  case Op::write:
    buf(Output + ins.a, frame, 1);
    break;
  case Op::clear:
  case Op::mix:
  case Op::gain:
  case Op::copy:
  case Op::biquad:
    buf(ins.a, 0, int(vm.buffer(ins.a).size));
    break;
  default:
    break;
  }
  return k;
}
} // namespace dsp

#include "dsp/debug.hpp"
namespace dsp {
double Cell::read(Rack &rack) const {
  if (at < 0 || part < -1 || part >= int(rack.parts.size()))
    return 0;
  if (part < 0)
    return buffer >= 0 && buffer < Buffers && size_t(at) < rack.shared[buffer].size()
               ? decode(rack.shared[buffer][at])
               : 0;
  auto &vm = *rack.parts[part].vm;
  if (buffer < 0)
    return vm.value(at);
  if (buffer == 24 || buffer == 25)
    return (buffer == 24 ? vm.incoming : vm.outgoing).word(at);
  auto v = vm.buffer(buffer);
  return unsigned(at) < v.size ? decode(v.data[at]) : 0;
}
Debugger::Debugger(Rack &r) : rack(r) {
  rack.context = this;
  rack.onExternal = [](void *ctx, Rack::Write w, int e, bool changed) {
    static_cast<Debugger *>(ctx)->observe(w, e, changed);
  };
}
Debugger::~Debugger() {
  rack.onExternal = nullptr;
  rack.context = nullptr;
}
void Debugger::observe(Rack::Write w, int e, bool changed) {
  if (follow.inside(w)) {
    last = rack.steps;
    event = e;
    writer = pc = -1;
    // The allocator can be driven by a local batch before the first host event.
    // Reuse the retained EMIT site for that single handoff.
    if (e < 0 && rack.delivery && rack.phase == Rack::Events) {
      auto &d = rack.batch[rack.delivery - 1];
      writer = d.from;
      auto &o = rack.parts[writer].vm->outgoing.origins[d.record];
      last = o.step;
      pc = o.pc;
    }
  }
  for (auto &s : stops)
    if ((s.op == 12 && w.part == -1 && w.buffer >= 0 &&
         std::any_of(rack.instruments.begin(), rack.instruments.end(),
                     [&](auto &inst) {
                       auto slot = int(s.test) - 1;
                       return slot >= 0 && slot < int(inst.voices.size()) && inst.bus == w.buffer &&
                              inst.base + slot * 3 + 2 == w.first &&
                              inst.voices[slot].mode == Voice::Key;
                     })) ||
        ((s.op == 7 || (s.op == 8 && changed)) && s.cell.inside(w)))
      external = true;
}
bool Debugger::begin(int n, const float *const *inputs, std::span<const Event> list) {
  clear();
  // A silent block can still have later MIDI events. Leave its first frame
  // available for a counted run, even if it starts with no runnable opcode.
  rack.until = 0;
  bool ready = rack.begin(n, inputs, list);
  rack.until = -1;
  return ready;
}
Debugger::Result Debugger::drive(int stepLimit, int frameLimit, bool armed, bool skipCurrent,
                                 bool live) {
  armed = armed && !stops.empty();
  const bool track = follow.part >= -1;
  struct Reset {
    int &value;
    ~Reset() { value = -1; }
  } reset{rack.until};
  rack.until = frameLimit;
  if (!rack.active() && rack.phase != Rack::End &&
      ((stepLimit >= 0 && int(rack.steps) >= stepLimit) || rack.frame == frameLimit))
    return Count;
  if (rack.current < 0 && rack.frame < rack.frames && rack.phase != Rack::End)
    rack.schedule();
  if (!armed && stepLimit < 0 && frameLimit < 0 && !track)
    return rack.run(!live) ? Boundary : Faulted;
  if (armed && external && !skipCurrent) {
    external = false;
    return Watchpoint;
  }
  external = false;
  while (rack.active()) {
    if ((stepLimit >= 0 && int(rack.steps) >= stepLimit) ||
        (frameLimit >= 0 && rack.frame >= frameLimit))
      return Count;
    const int who = rack.current, at = rack.parts[who].vm->trace().pc;
    Rack::Write spans[9];
    int n = (armed || track) ? rack.destinations(spans) : 0;
    auto writes = [&](Cell cell) {
      for (int i = 0; i < n; ++i)
        if (cell.inside(spans[i]))
          return true;
      return false;
    };
    bool hit = false;
    std::array<double, 64> old{};
    if (armed)
      for (size_t k = 0; k < stops.size() && k < old.size(); k++) {
        auto &b = stops[k];
        if (b.op >= 9)
          continue;
        if (b.op >= 7) {
          if (writes(b.cell)) {
            if (b.op == 7)
              hit = true;
            else
              old[k] = b.cell.read(rack);
          }
        } else if (!skipCurrent && b.pc == at && b.cell.part == who) {
          double v = b.cell.read(rack);
          if (!b.op || (b.op == 1 && v == b.test) || (b.op == 2 && v != b.test) ||
              (b.op == 3 && v < b.test) || (b.op == 4 && v <= b.test) ||
              (b.op == 5 && v > b.test) || (b.op == 6 && v >= b.test))
            return Breakpoint;
        }
      }
    skipCurrent = false;
    auto &outgoing = rack.parts[who].vm->outgoing;
    auto written = outgoing.count, lost = outgoing.dropped;
    int before = rack.steps;
    rack.step(!live);
    if (rack.active() && rack.parts[rack.current].vm->trace().fault != Fault::None)
      return Faulted;
    if (track && writes(follow) && last != int(rack.steps)) {
      last = before;
      writer = who;
      pc = at;
      event = -1;
    }
    if (armed) {
      for (size_t k = 0; k < stops.size() && k < old.size(); k++) {
        auto &b = stops[k];
        if (b.op == 11 && outgoing.dropped > lost)
          hit = true;
        if ((b.op == 9 || b.op == 10 || b.op == 13) && outgoing.count > written) {
          auto note = outgoing.get(written);
          if ((b.op == 9 && note.attack() && note.data1 == b.test) ||
              (b.op == 13 && note.release() && note.data1 == b.test) ||
              (b.op == 10 && note.kind() == 176 && note.data1 == b.cell.at && note.data2 >= b.test))
            hit = true;
        }
        if (b.op == 8 && writes(b.cell) && old[k] != b.cell.read(rack))
          hit = true;
      }
      if (hit || external) {
        external = false;
        return Watchpoint;
      }
    }
  }
  return rack.frame < rack.frames ? Count : Boundary;
}
} // namespace dsp
