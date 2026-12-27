#pragma once
#include "../../D01/final/contract.hpp"
#include "contract.hpp"

namespace splice {
using namespace minimidi;
using namespace minimidi::calls;

class Level {
  unsigned percent = 100;

public:
  Status set(unsigned value) noexcept {
    if (value > 100)
      return Status::invalid;
    percent = value;
    return Status::ok;
  }
  float get() const noexcept { return percent * 0.01f; }
};

inline float scale(std::int16_t sample, float level) noexcept {
  return sample * (1.f / 32768.f) * level;
}
struct Preview {
  float frames[32];
};
inline Status convert(const Pcm &source, const Level &level, unsigned count,
                      Preview &out) noexcept {
  if (!count || count > 32)
    return Status::invalid;
  const auto gain = level.get();
  for (unsigned i = 0; i < count; ++i)
    out.frames[i] = scale(source.sample[i], gain);
  return Status::ok;
}

// Choose the first minimum jump after the previous loop tail.
inline Status cut(const Pcm &head, std::int16_t tail, unsigned candidates,
                  unsigned &frame) noexcept {
  if (!candidates || candidates > 32)
    return Status::invalid;
  int best = 65536;
  for (unsigned i = 0; i < candidates; ++i) {
    int jump = int(head.sample[i]) - tail;
    if (jump < 0)
      jump = -jump;
    if (jump < best) {
      best = jump;
      frame = i;
    }
  }
  return Status::ok;
}

// Illustrative build costs for admission arithmetic only.
constexpr Bound<&Level::get> readLevel{7, Path::block, 1, 6};
constexpr Bound<&Level::set> writeLevel{7, Path::service, 1, 8};
constexpr Bound<&scale> sampleCost{7, Path::block, 1, 5};
constexpr Bound<&convert> base{7, Path::block, 32, 90};
constexpr auto conversion =
    base.including(readLevel, 1).including(sampleCost, 1, 32);
constexpr Bound<&cut> search{7, Path::service, 32, 400};
template <auto F>
constexpr bool admit(Bound<F> bound, Path caller, std::uint64_t units,
                     unsigned remaining) {
  return units && bound.fits(7, caller, units, remaining);
}

// Slot 0 or 1 selects an immutable prepared asset. Null is deliberate silence.
struct Library {
  const Pcm *slots[2];
  Status lookup(unsigned index, const Pcm *&out) const noexcept {
    if (index >= 2)
      return Status::invalid;
    out = slots[index];
    return Status::ok;
  }
};
struct Route {
  unsigned slot;
  Block due;
};
struct Binding {
  const Pcm *asset;
  Block due;
};
using Routes = Queue<Route, Binding, 2>;

// Owner consumes once on the target turn or later. Never wait in audio.
enum class Decision { waiting, hit, silent, late, error };
inline Decision collect(Routes &routes, Routes::Ticket ticket, Block now,
                        const Pcm *&next) noexcept {
  Binding b{};
  auto status = routes.poll(ticket, b);
  if (status == Status::pending)
    return Decision::waiting;
  if (status != Status::ok)
    return Decision::error;
  if (now != b.due)
    return Decision::late;
  next = b.asset;
  return next ? Decision::hit : Decision::silent;
}
} // namespace splice
