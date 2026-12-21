#pragma once
#include "station.hpp"
#include <algorithm>
namespace lab {
constexpr unsigned uartPort(unsigned i) {
  return i + 1;
}
static_assert(uartPort(0) == 1 && uartPort(1) == 2 && mm::nports == 3);
struct Streams {
  mm::Station &station;
  void reset(unsigned p) { station.disconnect(p); }
  void receive(unsigned p, char c) {
    if (c == 0x1d && !station.ports[p].binary) {
      reset(p);
      return;
    } // Ctrl-] starts a new session
    station.feed(p, {&c, 1});
  }
  template <class Writer> size_t drain(unsigned p, size_t limit, Writer write) {
    auto &out = station.ports[p].output;
    if (out.empty() || !limit) return 0;
    auto n = write(out.data(), std::min(limit, out.size()));
    out.erase(0, n);
    if (out.empty()) std::string{}.swap(out);
    return n;
  }
};
} // namespace lab
