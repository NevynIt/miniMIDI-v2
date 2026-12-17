#include "dsp/rack.hpp"
namespace dsp {
bool Rack::audible(int i) const {
  auto &p = parts[i];
  return !p.disabled && !p.asleep;
}
void Rack::publish(int g, int v, Hook hook) {
  auto &inst = instruments[g];
  auto &voice = inst.voices[v];
  unsigned cell = inst.base + v * 3;
  auto *dst = shared[inst.bus].data() + cell;
  const Sample values[] = {encode(std::max(0, voice.key) / 127.), encode(voice.velocity / 127.),
                           encode(hook == Hook::Attack ? 1 : 0)};
  for (int j = 0; j < 3; j++) {
#ifndef DSP_CORE_ONLY
    const bool changed = dst[j] != values[j];
#endif
    dst[j] = values[j];
#ifndef DSP_CORE_ONLY
    if (onExternal)
      onExternal(context, {-1, inst.bus, int(cell) + j, 1}, eventIndex - 1, changed);
#endif
  }
  for (auto &part : parts)
    if (part.group == g && part.voice == v) {
      auto &vm = *part.vm;
      if (hook == Hook::Attack) {
        if (part.disabled) {
          auto old = vm.s;
          vm.reset();
          for (int i = 0; i < RegCount; i++)
            if (vm.p.regs[i].kind == "param") {
              vm.s.r[i] = old.r[i];
              vm.refresh(i);
            }
          part.disabled = false;
          part.started = false;
        }
        part.asleep = false;
        vm.finished = false;
      }
      part.pending = hook;
    }
}
void Rack::apply(const Event &e) {
  if (e.type == Event::Control || e.type == Event::CC || e.type == Event::Trigger) {
    for (size_t j = 0; j < parts.size(); j++) {
      auto &p = parts[j];
      if (p.group >= 0) {
        auto &i = instruments[p.group];
        if (e.type == Event::CC && ((i.source && e.source && i.source != e.source) ||
                                    (i.channel && e.channel && i.channel != e.channel)))
          continue;
      }
      auto &vm = *p.vm;
      if (e.type == Event::Trigger) {
        if (p.group < 0)
          p.pending = Hook(e.a);
      } else {
        auto set = [&](int reg, double value) {
#ifndef DSP_CORE_ONLY
          Word previous = vm.s.r[reg];
#endif
          vm.control(reg, value);
#ifndef DSP_CORE_ONLY
          if (onExternal)
            onExternal(context, {int(j), -1, reg, 1}, eventIndex - 1, previous != vm.s.r[reg]);
#endif
        };
        if (e.type == Event::Control) {
          if (p.definition == e.a && e.b < RegCount && vm.p.regs[e.b].kind == "param")
            set(e.b, e.value);
        } else
          for (int r = 0; r < RegCount; r++)
            if (vm.p.regs[r].cc == e.a)
              set(r, vm.mapped(r, e.b));
      }
    }
    if (e.type != Event::CC || (e.a != 64 && e.a != 123 && e.a != 120))
      return;
  }
  for (int g = 0; g < int(instruments.size()); g++)
    allocate(instruments[g], clock, e, [&](int v, Hook h) { publish(g, v, h); });
}

bool Rack::begin(int n, const float *const *input, std::span<const Event> list) {
  if (n < 1 || n > Frames || list.size() > MaxEvents || parts.empty())
    return false;
  int last = -1;
  for (auto &e : list) {
    if (e.frame < last || e.frame >= n || e.type < 0 || e.type > Event::Panic || e.source < 0 ||
        e.source > 255 || e.channel < 0 || e.channel > 16 || e.a < 0 || e.a > 127 || e.b < 0 ||
        e.b > 127 || !std::isfinite(e.value) || (e.type == Event::Trigger && (e.a < 1 || e.a > 3)))
      return false;
    last = e.frame;
  }
  std::copy(list.begin(), list.end(), events.begin());
  frames = n;
  count = list.size();
  steps = eventIndex = frame = scan = 0;
  phase = Setup;
  for (int b = 0; b < Buffers; b++)
    if (streaming[b])
      std::fill_n(shared[b].data(), n, Sample{});
  auto copyInput = [&](int c, Sample *dst) {
    for (int k = 0; k < n; k++) {
      float x = input && input[c] ? input[c][k] : 0;
      dst[k] = encode(std::isfinite(x) ? std::clamp(x, -1.f, 1.f) : 0.f);
    }
  };
  for (int c = 0; c < Channels; c++)
    if (inputBus[c] >= 0)
      copyInput(c, shared[inputBus[c]].data());
  for (auto &p : parts) {
    auto &vm = *p.vm;
    p.started = false;
    p.pending = Hook::Count;
    vm.prepare(n);
    for (int c = 0; c < vm.p.inputs; c++)
      copyInput(c, vm.mem[Input + c].data());
  }
  schedule();
  return true;
}
void Rack::schedule() {
  current = -1;
  while (phase != End) {
    if (phase == Events) {
#ifndef DSP_CORE_ONLY
      if (frame > 0 && frame == until && std::none_of(parts.begin(), parts.end(), [](auto &p) {
            return !p.disabled && !p.asleep && p.vm->hooks[int(Hook::Sample)] >= 0;
          }))
        return;
#endif
      if (eventIndex < count && events[eventIndex].frame == frame) {
        apply(events[eventIndex++]);
        phase = Hooks;
      } else
        phase = Blocks;
      scan = 0;
    }
    while (scan < int(parts.size())) {
      int j = scan++;
      auto &p = parts[j];
      auto &vm = *p.vm;
      if (p.disabled)
        continue;
      Hook h = Hook::Count;
      if (phase == Setup && vm.s.fresh) {
        h = Hook::Setup;
        vm.s.fresh = false;
      } else if (phase == Hooks && p.pending != Hook::Count) {
        if (vm.s.fresh) {
          vm.s.fresh = false;
          --scan;
          h = Hook::Setup;
        } else {
          h = p.pending;
          p.pending = Hook::Count;
        }
      } else if (!p.asleep) {
        if (phase == Blocks && !p.started) {
          h = Hook::Block;
          p.started = true;
        }
        if (phase == Samples)
          h = Hook::Sample;
        if (phase == After)
          h = Hook::Post;
      }
      if (h == Hook::Count)
        continue;
      vm.invoke(h, frame);
      if (vm.running()) {
        current = j;
        return;
      }
    }
    scan = 0;
    if (phase == Setup || phase == Hooks) {
      if (phase == Hooks)
        for (auto &p : parts)
          if (p.group >= 0) {
            auto &i = instruments[p.group];
            if (!i.continuous && !i.voices[p.voice].mode)
              p.asleep = true;
          }
      phase = Events;
    } else if (phase == Blocks) {
      phase = Samples;
#ifndef DSP_CORE_ONLY
      if (frame == until && std::none_of(parts.begin(), parts.end(), [](auto &p) {
            return !p.disabled && !p.asleep && p.vm->hooks[int(Hook::Sample)] >= 0;
          }))
        return;
#endif
    } else if (phase == Samples) {
      for (auto &p : parts)
        if (p.group >= 0 && !p.asleep && p.vm->finished) {
          auto &inst = instruments[p.group];
          p.asleep = !inst.continuous;
          if (!inst.voices[p.voice].mode)
            continue;
          if (std::none_of(parts.begin(), parts.end(), [&](auto &b) {
                return p.group == b.group && p.voice == b.voice && !b.vm->finished && !b.disabled;
              }))
            instruments[p.group].voices[p.voice].mode = Voice::Idle;
        }
      if (frame + 1 == frames)
        phase = After;
      else {
        ++frame;
        phase = Events;
      }
    } else if (phase == After) {
      phase = End;
      frame = frames;
    }
  }
}
void Rack::fault(Part &p) {
  p.disabled = true;
  p.vm->fallback();
}
bool Rack::step(bool debug) {
  if (current < 0 && phase != End)
    schedule();
  if (current < 0)
    return false;
  auto &p = parts[current];
  auto &vm = *p.vm;
  if (vm.running()) {
    vm.step();
    ++steps;
  }
  if (vm.trace().fault != Fault::None) {
    if (debug)
      return false;
    fault(p);
  }
  if (!vm.running())
    schedule();
  return current >= 0;
}
bool Rack::run(bool debug) {
#ifndef DSP_CORE_ONLY
  if (!active() && phase != End)
    schedule();
#endif
  while (active()) {
    auto &p = parts[current];
    unsigned before = p.vm->trace().steps;
    while (p.vm->running())
      p.vm->step();
    steps += p.vm->trace().steps - before;
    if (p.vm->trace().fault != Fault::None) {
      if (debug)
        return false;
      fault(p);
    }
    schedule();
  }
  return true;
}
float Rack::output(int ch, int index) const {
  if (ch < 0 || ch >= Channels || index < 0 || index >= frames)
    return 0;
  double value = outputBus[ch] < 0 ? 0 : decode(shared[outputBus[ch]][index]);
  for (auto &p : parts)
    if (p.mix && !p.disabled) {
      auto &vm = *p.vm;
      int o = vm.p.outputs == 1 ? 0 : ch;
      if (o < vm.p.outputs)
        value += decode(vm.mem[Output + o][index]);
    }
  return float(std::clamp(value, -1., 1.));
}
} // namespace dsp
