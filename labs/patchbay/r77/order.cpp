#include "order.hpp"

namespace unison {
void Ordered::report(Bridge &b, const r48::Packet &packet, uint32_t result,
                     uint32_t waited, uint32_t skipped) const {
  if (trace)
    trace({packet, result, b.gates(), waited, skipped});
}

void Ordered::expect(unsigned source, uint32_t first) {
  if (source < 2 && first && !streams[source].bound) {
    auto &s = streams[source];
    s.last = first - 1;
    s.bound = true;
  }
}

void Ordered::reset() {
  for (auto &s : streams)
    s = {};
}

void Ordered::start(Bridge &b, uint32_t slot, unsigned source,
                    const r48::Binding &old) {
  now = slot;
  auto &s = streams[source];
  const uint32_t cut = s.cut;
  s.cut = 0;
  const auto &active = b.owners().ports[source];
  if (old.path != active.path && !b.owners().paused) {
    if (!active.path || !old.path) {
      for (unsigned i = 0; i < s.count; ++i)
        report(b, s.queue[i].packet, Cancelled, now - s.queue[i].arrived);
      s = {};
    } else if (s.bound &&
               cut > (s.ranges ? s.spans[s.ranges - 1].end : s.last)) {
      if (s.ranges == 2) {
        // Explicit overload. Retire only the oldest unfinished span.
        report(b, {old.generation, cut, uint8_t(source), old.path, 0, 0, 0},
               HistoryFull);
        expire(b, source, s.spans[0].end);
      }
      if (cut > s.last)
        s.spans[s.ranges++] = {cut, old.generation, now, old.path};
    }
  }
}

void Ordered::Stream::retire(uint32_t serial, bool received) {
  const uint32_t n = serial - last;
  delivered = (n < 32 ? delivered << n : 0u) | unsigned(received);
  last = serial;
  while (ranges && last >= spans[0].end) {
    spans[0] = spans[1];
    --ranges;
  }
}

uint32_t Ordered::emit(Bridge &b, Stream &s, const Waiting &item) {
  // The original wire identity has already passed the serial range check.
  // Resolve its logical destination locally. Keep the original in the log.
  auto local = item.packet;
  const auto &port = b.owners().ports[local.source];
  local.generation = port.generation;
  local.path = port.path;
  const uint32_t result = b.accept(local);
  s.retire(local.serial, true);
  report(b, item.packet, result, now - item.arrived);
  return result;
}

void Ordered::drain(Bridge &b, Stream &s) {
  while (s.count && s.queue[0].packet.serial == s.last + 1) {
    emit(b, s, s.queue[0]);
    --s.count;
    for (unsigned j = 0; j < s.count; ++j)
      s.queue[j] = s.queue[j + 1];
  }
}

uint32_t Ordered::receive(Bridge &b, const r48::Packet &p) {
  if (p.source >= 2 || !p.serial || p.key > 127 || p.value > 127)
    return r48::Invalid;
  // Only short messages supported by this particular R48 receiver may
  // consume serials. Keep invalid traffic from displacing a valid release.
  const unsigned op = p.status >> 4;
  if (op != 8 && op != 9 && !(op == 11 && p.key == 64))
    return r48::Invalid;
  auto &s = streams[p.source];
  const auto &port = b.owners().ports[p.source];
  if (b.owners().paused)
    return r48::Muted;
  auto path = port.path;
  auto gen = port.generation;
  if (p.serial > s.last)
    for (unsigned i = 0; i < s.ranges; ++i)
      if (p.serial <= s.spans[i].end) {
        path = s.spans[i].path;
        gen = s.spans[i].generation;
        break;
      }
  if (!path || path != p.path || gen != p.generation)
    return r48::Stale;
  if (!s.bound) {
    if (p.serial <= port.last)
      return r48::Duplicate;
    expect(p.source, p.serial);
  }
  if (p.serial <= s.last) {
    const uint32_t age = s.last - p.serial;
    if (age < 32 && (s.delivered & (1u << age)))
      return r48::Duplicate;
    return Expired;
  }
  if (p.serial == s.last + 1) {
    auto result = emit(b, s, {p, now});
    drain(b, s);
    return result;
  }

  // The missing head never needs a queue cell. Even a full queue can drain.
  unsigned i = 0;
  while (i < s.count && s.queue[i].packet.serial < p.serial)
    ++i;
  if (i < s.count && s.queue[i].packet.serial == p.serial)
    return r48::Duplicate;
  if (s.count == Capacity)
    return Overflow;
  for (unsigned j = s.count; j > i; --j)
    s.queue[j] = s.queue[j - 1];
  s.queue[i] = {p, now};
  ++s.count;
  return Held;
}

void Ordered::expire(Bridge &b, unsigned source, uint32_t end) {
  auto &s = streams[source];
  while (s.last < end) {
    const auto &port = b.owners().ports[source];
    const uint32_t first = s.last + 1;
    const uint32_t until = s.count && s.queue[0].packet.serial <= end
                               ? s.queue[0].packet.serial - 1
                               : end;
    s.retire(until, false);
    report(b, {port.generation, first, uint8_t(source), port.path, 0, 0, 0},
           Gap, 0, until - first + 1);
    drain(b, s);
  }
}

void Ordered::finish(Bridge &b) {
  for (unsigned src = 0; src < 2; ++src) {
    auto &s = streams[src];
    // Process all arrivals in the deadline slot before retiring any gap.
    while (s.ranges && now - s.spans[0].since >= Wait)
      expire(b, src, s.spans[0].end);
    uint32_t end = 0;
    for (unsigned i = 0; i < s.count; ++i)
      if (now - s.queue[i].arrived >= Wait)
        end = s.queue[i].packet.serial - 1;
    if (end)
      expire(b, src, end);
  }
}
} // namespace unison
