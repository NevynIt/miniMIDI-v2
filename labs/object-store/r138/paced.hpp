#pragma once
#include "storage.hpp"
namespace files {
// A bounded digital sink. No clocks or I/O pins are configured here. Tick
// only reads published bytes. Bytes being refilled cannot reach the consumer.
struct Paced {
  alignas(4) uint8_t ring[8 * 2048];
  Device *d{};
  unsigned capacity{}, used{}, sent{}, due{}, last{}, deadline{}, refills{},
      underruns{}, lost{}, miss{}, low{}, worst{}, gap{}, crc{}, startup{},
      elapsed{}, blocks{};
  static constexpr unsigned payload = tide::frames * 6;
  static void step(void *ctx) { static_cast<Paced *>(ctx)->tick(); }
  unsigned available() const { return sent > used ? sent - used : 0; }
  void tick() {
    unsigned now = d->us();
    gap = std::max(gap, now - last);
    last = now;
    if (used == payload || int32_t(now - due) < 0)
      return;
    // Never wait or refill here. One block per deadline, all stereo samples
    // accounted for, including any silence substituted on an underrun.
    const unsigned bytes = std::min(payload - used, 288u);
    unsigned ready = available();
    low = std::min(low, ready);
    if (ready < bytes) {
      ++underruns;
      lost += bytes;
      for (unsigned i = 0; i < bytes; i += 6) {
        static const uint8_t zero[6]{};
        crc = samples::update(crc, zero, 6);
      }
    } else {
      unsigned pos = used % capacity, n = std::min(capacity - pos, bytes);
      crc = samples::update(crc, ring + pos, n);
      if (n < bytes)
        crc = samples::update(crc, ring, bytes - n);
    }
    ++blocks;
    used += bytes;
    due += 1000;
    if (int32_t(d->us() - due) > 0)
      ++miss;
  }
  bool run(Device &device, unsigned pages, Store &v, File &f) {
    if (pages < 2 || pages > 8 || device.during)
      return false;
    d = &device;
    capacity = pages * 2048;
    used = sent = blocks = refills = underruns = lost = miss = worst = gap =
        startup = elapsed = 0;
    low = capacity;
    crc = ~0u;
    unsigned first = d->us();
    if (!v.mount(device) || !v.open(f, tide::wave) || f.size() != tide::bytes ||
        !v.seek(f, 512))
      return false;
    deadline = first + 12000000;
    while (used < payload) {
      if (!d->poll() || int32_t(d->us() - deadline) >= 0)
        return false;
      if (sent < payload && available() <= capacity - 2048) {
        unsigned got = 0, start = d->us();
        if (!v.read(f, ring + sent % capacity, 2048, got) || got != 2048)
          return false;
        worst = std::max(worst, unsigned(d->us() - start));
        sent += 2048;
        ++refills;
        if (sent == capacity) {
          last = due = d->us();
          startup = last - first;
          d->load = this;
          d->during = step;
        }
      }
    }
    elapsed = d->us() - first - startup;
    crc = ~crc;
    return v.close(f);
  }
  bool play(Device &device, unsigned pages, Store &v, File &f) {
    bool ok = run(device, pages, v, f);
    device.during = nullptr;
    device.load = nullptr;
    v.detach();
    return ok;
  }
};
} // namespace files
