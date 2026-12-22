#include "patchbay/engine.hpp"
#include <algorithm>
#include <cmath>
#include <new>

namespace patchbay {
const char *message(Error code) {
  switch (code) {
  case Error::ok:
    return "Applied";
  case Error::port:
    return "Unknown port";
  case Error::direction:
    return "Connect an output to an input";
  case Error::kind:
    return "Signal types must match";
  case Error::capacity:
    return "Capacity reached";
  case Error::chain:
    return "Invalid insert";
  case Error::window:
    return "Outside processing window";
  case Error::stale:
    return "Device is absent or has changed";
  case Error::busy:
    return "Wrong tick phase";
  }
  return "Unknown error";
}

Engine::Engine() = default;
void Block::prepare(Kind type) {
  if (type == kind)
    return;
  // Placement construction switches the active union member in fixed storage.
  if (type == Kind::audio)
    new (this) Block(Audio{});
  else
    new (this) Block();
}
bool Block::push(Event e) {
  if (kind != Kind::midi)
    return false;
  if (count >= maxEvents) {
    ++dropped;
    return false;
  }
  unsigned i = count++;
  while (i && events[i - 1].offset > e.offset) {
    events[i] = events[i - 1];
    --i;
  }
  events[i] = e;
  return true;
}
void Block::clear(Kind k, unsigned frames) {
  prepare(k);
  count = 0;
  dropped = 0;
  if (k == Kind::audio)
    std::fill_n(pcm, frames, AudioValue{});
}
Error Chain::add(Insert f) {
  if (count >= maxInserts)
    return Error::capacity;
  fx[count++] = f;
  return Error::ok;
}
Error Chain::remove(unsigned i) {
  if (i >= count || count > maxInserts)
    return Error::chain;
  for (unsigned j = i + 1; j < count; ++j)
    fx[j - 1] = fx[j];
  fx[--count] = {};
  return Error::ok;
}
Error Chain::move(unsigned i, unsigned to) {
  if (i >= count || to >= count || count > maxInserts)
    return Error::chain;
  auto f = fx[i];
  while (i < to) {
    fx[i] = fx[i + 1];
    ++i;
  }
  while (i > to) {
    fx[i] = fx[i - 1];
    --i;
  }
  fx[to] = f;
  return Error::ok;
}

int Wiring::find(Cable c) const {
  for (int i = 0; i < count && i < int(maxRoutes); ++i)
    if (c.same(cables[i]))
      return i;
  return -1;
}
Error Wiring::set(Cable c, bool on) {
  if (count > maxRoutes)
    return Error::capacity;
  int i = find(c);
  if (on && i < 0) {
    if (count == maxRoutes)
      return Error::capacity;
    cables[count++] = c;
  } else if (!on && i >= 0) {
    for (++i; i < count; ++i)
      cables[i - 1] = cables[i];
    cables[--count] = {};
  }
  return Error::ok;
}
Error Wiring::online(Id p, bool available) {
  if (p >= maxPorts)
    return Error::port;
  if (absent[p] == available) {
    absent[p] = !available;
    ++generation[p];
  }
  return Error::ok;
}

Id Engine::node(Run fn, void *user) {
  if (started || nodeCount >= maxNodes)
    return none;
  auto &u = units[nodeCount];
  u.run = fn;
  u.user = user;
  return nodeCount++;
}
Id Engine::port(Id owner, Side side, Kind kind, const char *name) {
  if (started || owner >= nodeCount || portCount == maxPorts || !name)
    return none;
  Id p = portCount++;
  live[p].prepare(kind);
  raw[p].prepare(kind);
  ports_[p] = {name, kind, side, owner};
  nextPort[p] = units[owner].first;
  units[owner].first = p;
  return p;
}
Engine::Return Engine::addReturn(Kind k, const char *name) {
  if (started || returnCount >= maxDelays || portCount + 2 > maxPorts || !name)
    return {};
  Id n = node();
  if (n == none)
    return {};
  Unit &u = units[n];
  u.in = port(n, Side::sink, k, name);
  u.out = port(n, Side::source, k, name);
  u.memory = returnCount++;
  history[u.memory].prepare(k);
  return {u.in, u.out};
}

const Wiring &Engine::active() const { return plans[current].wire; }
const Wiring &Engine::requested() const { return plans[pending == none ? current : pending].wire; }
Wiring &Engine::edit() {
  draft = requested();
  return draft;
}
unsigned Engine::delays() const { return plans[current].delayCount; }
State Engine::state(Cable c, bool preview) const {
  auto &plan = plans[preview && pending != none ? pending : current];
  int i = plan.wire.find(c);
  if (i < 0)
    return State::off;
  if (plan.wire.absent[c.from] || plan.wire.absent[c.to])
    return State::pending;
  return plan.delay[i] == none ? State::live : State::delayed;
}
Id Engine::previousDelay(Cable cable, const Wiring &w) const {
  for (Id p : {cable.from, cable.to})
    if (active().generation[p] != w.generation[p])
      return none;
  int old = active().find(cable);
  return old >= 0 ? plans[current].delay[old] : none;
}

// Compile only on edits. Each bit marks a downstream node. A Return presents
// last tick's output immediately and gathers its new input after all nodes.
Error Engine::compile(Plan &plan) {
  static_assert(maxNodes <= 32);
  const Wiring &w = plan.wire;
  if (w.count > maxRoutes)
    return Error::capacity;
  std::fill_n(plan.head, maxPorts, none);
  std::fill_n(plan.delay, maxRoutes, none);
  std::fill_n(plan.saveRaw, maxPorts, false);
  plan.delayCount = 0;
  for (unsigned p = 0; p < maxPorts; ++p) {
    const Chain &ch = w.chains[p];
    if (p >= portCount && (ch.count || w.absent[p] || w.generation[p]))
      return Error::port;
    if (ch.count > maxInserts)
      return Error::chain;
    for (unsigned j = 0; j < ch.count; ++j) {
      auto &fx = ch.fx[j];
      if (!fx.apply || fx.kind != ports_[p].kind)
        return Error::chain;
#ifndef PATCHBAY_FIXED16
      if (!std::isfinite(fx.parameter))
        return Error::chain;
#endif
    }
  }
  uint32_t reach[maxNodes]{};
  uint8_t priority[maxRoutes]{};
  const Plan &base = plans[pending == none ? current : pending];
  for (int i = int(w.count) - 1; i >= 0; --i) {
    auto c = w.cables[i];
    if (c.from >= portCount || c.to >= portCount)
      return Error::port;
    auto &a = ports_[c.from];
    auto &b = ports_[c.to];
    if (a.side != Side::source || b.side != Side::sink)
      return Error::direction;
    if (a.kind != b.kind)
      return Error::kind;
    if (w.find(c) != i)
      return Error::port;
    priority[i] = none;
    if (w.absent[c.from] || w.absent[c.to])
      continue;
    // Traverse each fan-in in stable cable order. Equal-time events retain
    // their input order, including Note Off immediately followed by Note On.
    plan.next[i] = plan.head[c.to];
    plan.head[c.to] = Id(i);
    if (c.original)
      plan.saveRaw[c.from] = true;
    if (units[b.owner].memory != none)
      continue;
    int old = base.wire.find(c);
    priority[i] = (old < 0 || base.wire.absent[c.from] || base.wire.absent[c.to])
                      ? 2
                      : (base.delay[old] != none ? 1 : 0);
  }
  // Keep the live forward graph first. Retry delayed cables before new ones,
  // so an unrelated edit cannot move a feedback delay onto a different cable.
  bool used[maxDelays]{};
  for (int pass = 0; pass < 3; ++pass)
    for (int i = 0; i < w.count; ++i) {
      if (priority[i] != pass)
        continue;
      auto c = w.cables[i];
      auto a = ports_[c.from].owner, b = ports_[c.to].owner;
      uint32_t bit = uint32_t(1) << a;
      if (a == b || (reach[b] & bit)) {
        if (returnCount + plan.delayCount >= maxDelays)
          return Error::capacity;
        ++plan.delayCount;
        auto d = previousDelay(c, w);
        if (d != none)
          used[d] = true;
        plan.delay[i] = d == none ? Id(maxDelays) : d;
        continue;
      }
      uint32_t more = reach[b] | (uint32_t(1) << b);
      for (unsigned n = 0; n < nodeCount; ++n)
        if (n == a || (reach[n] & bit))
          reach[n] |= more;
    }
  for (int i = 0; i < w.count; ++i)
    if (plan.delay[i] == maxDelays) {
      unsigned d = returnCount;
      while (d < maxDelays && used[d])
        ++d;
      if (d == maxDelays)
        return Error::capacity;
      plan.delay[i] = Id(d);
      used[d] = true;
    }
  uint32_t remaining = nodeCount == 32 ? ~uint32_t(0) : (uint32_t(1) << nodeCount) - 1;
  for (unsigned index = 0; index < nodeCount; ++index) {
    uint32_t dependencies = 0;
    for (unsigned j = 0; j < nodeCount; ++j)
      if (remaining & (uint32_t(1) << j))
        dependencies |= reach[j];
    uint32_t ready = remaining & ~dependencies;
    if (!ready)
      return Error::direction;
    Id n = 0;
    while (!(ready & (uint32_t(1) << n)))
      ++n;
    plan.order[index] = n;
    remaining &= ~(uint32_t(1) << n);
  }
  return Error::ok;
}
Error Engine::submit() {
  Id candidate = 0;
  while (candidate == current || candidate == pending)
    ++candidate;
  plans[candidate].wire = draft;
  Error e = compile(plans[candidate]);
  if (e == Error::ok) {
    started = true;
    pending = candidate;
  } else
    ++metrics.rejected;
  return e;
}
void Engine::activate() {
  auto &next = plans[pending];
  bool keep[maxDelays]{};
  for (unsigned i = 0; i < next.wire.count; ++i) {
    auto d = next.delay[i];
    if (d != none && previousDelay(next.wire.cables[i], next.wire) == d)
      keep[d] = true;
  }
  // Release the old contents before an automatic delay slot can be reused.
  for (unsigned d = returnCount; d < maxDelays; ++d)
    if (!keep[d])
      history[d].clear(history[d].kind, maxFrames);
  for (unsigned i = 0; i < next.wire.count; ++i) {
    auto d = next.delay[i];
    if (d != none)
      history[d].prepare(ports_[next.wire.cables[i].from].kind);
  }
  current = pending;
  pending = none;
  ++metrics.revision;
}
void Engine::flush() {
  for (auto &b : history)
    b.clear(b.kind, maxFrames);
  for (unsigned i = 0; i < portCount; ++i) {
    auto k = ports_[i].kind;
    live[i].clear(k, maxFrames);
    raw[i].clear(k, maxFrames);
  }
}
void Engine::panic() {
  silenced = true;
  flush();
  if (quiet)
    quiet(quietContext);
}
void Engine::resume() {
  if (silenced) {
    flush();
    silenced = false;
  }
}

Error Engine::begin(unsigned frames) {
  if (!frames || frames > maxFrames)
    return Error::window;
  if (open)
    return Error::busy;
  if (!started) {
    if (submit() != Error::ok)
      return Error::port;
  }
  if (pending != none)
    activate();
  length = frames;
  for (unsigned p = 0; p < portCount; ++p)
    live[p].clear(ports_[p].kind, frames);
  open = true;
  return Error::ok;
}
Error Engine::send(Id source, Event e) {
  if (source >= portCount)
    return Error::port;
  return send(source, e, active().generation[source]);
}
Error Engine::send(Id source, Event e, uint32_t generation) {
  if (!open)
    return Error::busy;
  if (source >= portCount || ports_[source].side != Side::source)
    return Error::port;
  if (ports_[source].kind != Kind::midi)
    return Error::kind;
  if (active().absent[source] || generation != active().generation[source]) {
    ++metrics.stale;
    return Error::stale;
  }
  if (e.offset >= length)
    return Error::window;
  if (silenced)
    return Error::ok;
  e.origin = source;
  return live[source].push(e) ? Error::ok : Error::capacity;
}
Error Engine::audio(Id source, const AudioValue *pcm, uint32_t generation) {
  if (!open)
    return Error::busy;
  if (!pcm || source >= portCount || ports_[source].side != Side::source)
    return Error::port;
  if (ports_[source].kind != Kind::audio)
    return Error::kind;
  if (active().absent[source] || generation != active().generation[source]) {
    ++metrics.stale;
    return Error::stale;
  }
  if (!silenced)
    std::copy_n(pcm, length, live[source].pcm);
  return Error::ok;
}

void Engine::copy(Block &to, const Block &from, Kind k) {
  ++metrics.copies;
  to.prepare(k);
  to.dropped = 0;
  if (k == Kind::midi) {
    to.count = from.count;
    std::copy_n(from.events, from.count, to.events);
  } else {
    std::copy_n(from.pcm, length, to.pcm);
    std::fill(to.pcm + length, to.pcm + maxFrames, AudioValue{});
  }
}
void Engine::sum(Block &to, const Block &from, Kind k) {
  ++metrics.merged;
  if (k == Kind::audio) {
    for (unsigned f = 0; f < length; ++f) {
#ifdef PATCHBAY_FIXED16
      // An arbitrary callback may itself be forwarding a wide sum.
      if (__builtin_add_overflow(to.pcm[f], from.pcm[f], &to.pcm[f]))
        to.pcm[f] = from.pcm[f] < 0 ? INT32_MIN : INT32_MAX;
#else
      to.pcm[f] += from.pcm[f];
#endif
    }
  } else
    for (unsigned i = 0; i < from.count; ++i) {
      auto e = from.events[i];
      // Delay is one tick. At a transition to shorter blocks, clamp to the
      // last available frame, preserving ordering and reporting the mismatch.
      if (e.offset >= length) {
        e.offset = length - 1;
        ++metrics.overruns;
      }
      to.push(e);
    }
}
void Engine::process(Id p) {
  auto &b = live[p];
  auto &ch = active().chains[p];
  auto kind = ports_[p].kind;
  if (active().absent[p]) {
    b.clear(kind, length);
    raw[p].clear(kind, length);
    return;
  }
  if (ch.count || plans[current].saveRaw[p])
    copy(raw[p], b, kind);
  metrics.highWater = std::max(metrics.highWater, b.count);
  for (unsigned i = 0; i < ch.count; ++i) {
    auto &fx = ch.fx[i];
    if (!fx.bypass) {
      ++applications[p];
      fx.apply(fx.context, b, length, fx.parameter);
    }
  }
  metrics.highWater = std::max(metrics.highWater, b.count);
  metrics.dropped += b.dropped;
}
void Engine::collect(Id p) {
  auto &plan = plans[current];
  for (Id i = plan.head[p]; i != none; i = plan.next[i]) {
    auto d = plan.delay[i];
    sum(live[p], d == none ? source(plan.wire.cables[i]) : history[d], ports_[p].kind);
  }
  process(p);
}
Error Engine::run() {
  if (!open)
    return Error::busy;
  open = false;
  ++metrics.ticks;
  auto &plan = plans[current];
  if (!silenced) {
    for (unsigned n = 0; n < nodeCount; ++n) {
      auto &u = units[plan.order[n]];
      if (u.memory != none) {
        auto &b = live[u.out];
        auto k = ports_[u.out].kind;
        sum(b, history[u.memory], k);
      } else {
        for (Id p = u.first; p != none; p = nextPort[p])
          if (ports_[p].side == Side::sink)
            collect(p);
        if (u.run) {
          ++u.calls;
          u.run(u.user, *this);
        }
      }
      for (Id p = u.first; p != none; p = nextPort[p])
        if (ports_[p].side == Side::source)
          process(p);
    }
    for (unsigned n = 0; n < nodeCount; ++n) {
      auto &u = units[n];
      if (u.memory != none) {
        collect(u.in);
        copy(history[u.memory], live[u.in], ports_[u.in].kind);
      }
    }
    for (unsigned i = 0; i < plan.wire.count; ++i)
      if (plan.delay[i] != none) {
        auto c = plan.wire.cables[i];
        copy(history[plan.delay[i]], source(c), ports_[c.from].kind);
      }
  }
  metrics.frames += length;
  return Error::ok;
}
} // namespace patchbay
