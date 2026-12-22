// Optional R159 adapter. Include its runtime directory on the compiler path.
#pragma once
#include "graph.hpp"
#include "rack.hpp"
namespace r158 {
template <unsigned Voices = 6, unsigned Pages = 4> struct RackAdapter {
  using Status = mm159::Status;
  mm159::Rack<Voices, Pages> rack;
  Status last = Status::ok;
  unsigned refused{};
  void *context{};
  bool (*system)(void *, Byte, const Event &){};

  static bool music(void *p, Byte slot, const Event &e) {
    auto &a = *static_cast<RackAdapter *>(p);
    if (e.status >= 0xf0)
      return !a.system || a.system(a.context, slot, e);
    // A refused local Program Change must not silence an existing voice or
    // prevent external delivery. Read last/refused for applied-state feedback.
    auto r = a.rack.send({e.time, slot, e.status, e.a, e.b});
    if (r != Status::ok) {
      a.last = r;
      ++a.refused;
    }
    return r != Status::time;
  }
  static Code admit(void *p, Mask slots, Mask fx) {
    auto &a = *static_cast<RackAdapter *>(p);
    if (fx)
      return Code::Unsupported;
    for (unsigned s = 1; s <= 16; ++s)
      if ((slots & bit(s)) && !a.rack.applied(s))
        return Code::Absent;
    return Code::Ok;
  }
  Player player() {
    return {this,
            music,
            nullptr,
            nullptr,
            [](void *p, Frame) {static_cast<RackAdapter*>(p)->rack.panic(); },
            nullptr,
            admit};
  }
  IO capture() {
    return {this, nullptr, [](void *p, Frame start, unsigned n, int16_t *x) {
              auto &r = static_cast<RackAdapter *>(p)->rack;
              if (r.frame() != start)
                return false;
              r.render(x, n);
              return true;
            }};
  }
  // Sole rack capture. With no connected sink, or during Panic, keep time
  // without publishing samples. Split blocks at every incoming event.
  Code render(Graph &g, unsigned n, Graph::Audio &scratch) {
    auto start = rack.frame();
    if (g.patch().rate != mm159::Rate)
      return Code::Format;
    auto r = g.render(start, n, scratch);
    if ((r == Code::Ok || r == Code::IO) && rack.frame() == start)
      for (unsigned i = 0; i < n; ++i)
        rack.tick();
    return r;
  }
};
} // namespace r158
