#pragma once
#include "../../D05/final/contract.hpp"
#include "contract.hpp"

namespace cliplog {
using namespace minimidi;
using namespace minimidi::timing;
using namespace minimidi::processing;

// Count rail samples across blocks, retaining observations until reported.
inline bool rail(Sample s) noexcept { return s == 32767 || s == -32768; }
struct Counter {
  static constexpr Work work{0, 1, 0, 0, 0, Entries::both};
  struct Setup {
    unsigned *snapshot;
  };
  static bool valid(Setup s) noexcept { return s.snapshot; }
  struct Ports {
    const Pcm &input;
  };
  unsigned hits = 0;
  Result process(Setup, Block, const Ports &ports) noexcept {
    for (auto s : ports.input.sample)
      if (rail(s) && hits < UINT32_MAX)
        ++hits;
    return Result::ok;
  }
  Result step(Setup s) noexcept {
    if (!hits)
      return Result::idle;
    *s.snapshot = hits;
    hits = 0;
    return Result::ok;
  }
};
struct Recorder {
  Job<Counter> job;
  Pcm input{};
  Result scan(Block b) noexcept { return job.pb(b, {input}); }
  Result report() noexcept { return job.rr(); }
};

// Model inclusive costs for a single SRAM build. Numbers are test inputs.
constexpr calls::Bound<&rail> test{1, calls::Path::block, 1, 10};
constexpr calls::Bound<&Recorder::scan> scanBase{1, calls::Path::block, 1, 680};
constexpr auto scanCost = scanBase.including(test, 1, 32);
static_assert(scanCost.fits(1, calls::Path::block, 1, 1000));

// Separate owner for one prepared scene page. Transfer launch and
// synchronized return are mandatory HAL duties, outside the optional turn.
struct Scene {
  alignas(64) std::uint8_t bytes[2048]{};
  hal::Input lane{bytes, sizeof bytes};
  hal::Input::Ticket ticket{};
  hal::Input::Ready published{};
  Result collect() noexcept {
    hal::Input::Ready view{};
    auto status = lane.poll(ticket, view);
    if (status == calls::Status::pending)
      return Result::idle;
    if (status != calls::Status::ok)
      return Result::fault;
    published = view;
    return Result::ok;
  }
};
} // namespace cliplog
