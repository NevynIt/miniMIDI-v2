#pragma once
#include "patchbay/engine.hpp"
#include <initializer_list>

namespace glasshouse {
// The binding is local to this rack. No track, note or program semantics
// are added to the engine. Supply a prepared insert and compatible port IDs.
struct Group {
  patchbay::Id track, fx, guest[2], bus[2];

  patchbay::Error select(patchbay::Engine &e, patchbay::Insert insert, unsigned next) const {
    using namespace patchbay;
    if (next > 1 || fx >= e.ports())
      return Error::port;
    auto &w = e.edit();
    // FX 1 is the only insert in this source chain. Stage the effect first.
    auto &chain = w.chains[fx];
    if (chain.count > 1)
      return Error::chain;
    chain.fx[0] = insert;
    chain.count = 1;
    // Remove the old pair before adding the new one, even at capacity.
    for (unsigned side : {1u - next, next}) {
      auto err = w.set({track, guest[side]}, side == next);
      if (err != Error::ok)
        return err;
      err = w.set({fx, bus[side]}, side == next);
      if (err != Error::ok)
        return err;
    }
    return e.submit(); // publish the whole draft at the next begin()
  }
};
} // namespace glasshouse
