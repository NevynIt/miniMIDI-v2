#pragma once
#include "../r75/bridge.hpp"

namespace unison {
// Only the instrument ingress knows about packet serials. The sender numbers
// one contiguous stream per logical endpoint, before choosing a transport.
class Ordered final : public Bridge::Ingress {
public:
  static constexpr unsigned Capacity = 4;
  static constexpr unsigned Wait = 16; // inclusive deadline, in 32-frame slots
  enum : uint32_t { Held = 16, Overflow, Gap, Expired, Cancelled, HistoryFull };
  struct Notice {
    r48::Packet packet;
    uint32_t result, gates, waited, skipped;
  };
  using Trace = void (*)(const Notice &);
  explicit Ordered(Trace trace = nullptr) : trace(trace) {}

  // Supply an agreed starting serial at binding if the first packet can
  // itself arrive out of order. R75 starts with an ordered first strike.
  void expect(unsigned source, uint32_t first);
  // Sender's final serial on the old path. Set before the same boundary
  // that publishes the move. With no announcement old traffic stays stale.
  void seal(unsigned source, uint32_t last) {
    if (source < 2)
      streams[source].cut = last;
  }

  void reset() override;
  void start(Bridge &, uint32_t slot, unsigned source,
             const r48::Binding &previous) override;
  uint32_t receive(Bridge &, const r48::Packet &) override;
  void finish(Bridge &) override;

  unsigned pending(unsigned source) const { return streams[source].count; }
  uint32_t through(unsigned source) const { return streams[source].last; }

private:
  struct Waiting {
    r48::Packet packet;
    uint32_t arrived;
  };
  struct Span {
    uint32_t end, generation, since;
    r48::Path path;
  };
  struct Stream {
    Waiting queue[Capacity];
    // Up to two unfinished route changes. Partition the serial space
    // by the control-plane cut, independent of packet arrival order.
    Span spans[2];
    uint32_t cut, last,
        delivered; // receipt bits for the last 32 retired serials
    uint8_t count, ranges;
    bool bound;
    void retire(uint32_t serial, bool received);
  };
  Stream streams[2]{};
  Trace trace;
  uint32_t now = 0;
  void report(Bridge &, const r48::Packet &, uint32_t result,
              uint32_t waited = 0, uint32_t skipped = 0) const;
  uint32_t emit(Bridge &, Stream &, const Waiting &);
  void drain(Bridge &, Stream &);
  void expire(Bridge &, unsigned source, uint32_t end);
};
} // namespace unison
