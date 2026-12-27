#include "support.hpp"
#include <cassert>
#include <cstdio>
using namespace splice;

static_assert(conversion.cycles == 256);
static_assert(admit(conversion, Path::block, 32, 256));
static_assert(!admit(conversion, Path::block, 1, 255));
static_assert(!admit(conversion, Path::block, UINT64_MAX, 500));
static_assert(admit(search, Path::service, 12, 400));
static_assert(!admit(search, Path::block, 12, 400));
static_assert(admit(writeLevel, Path::service, 1, 8));
static_assert(!base.including(search, 1).cycles);
static_assert(!base.including(sampleCost, 1, UINT64_MAX).cycles);
static_assert(!conversion.fits(8, Path::block, 32, 300));

int main() {
  Pcm head{{-32768, 32767, 20, 11, 9}};
  unsigned frame = 99;
  assert(cut(head, 10, 33, frame) == Status::invalid && frame == 99);
  assert(cut(head, 10, 5, frame) == Status::ok && frame == 3);
  Level level;
  assert(level.set(50) == Status::ok);
  assert(level.set(101) == Status::invalid && level.get() == 0.5f);
  Preview preview{};
  preview.frames[0] = 1;
  assert(convert(head, level, 33, preview) == Status::invalid &&
         preview.frames[0] == 1);
  assert(convert(head, level, 32, preview) == Status::ok &&
         preview.frames[0] == -0.5f);

  Library bank{{&head, nullptr}};
  const Pcm *next = nullptr;
  Routes q;
  Routes::Ticket a, b, c, x, y;
  Route first{}, second{};
  assert(q.submit({0, 4}, a) == Status::accepted);
  assert(q.submit({1, 5}, b) == Status::accepted);
  assert(q.submit({0, 6}, c) == Status::busy);
  assert(q.start(first, x) == Status::ok && first.due == 4);
  assert(q.start(second, y) == Status::ok && second.due == 5);
  // Complete in reverse order. No worker retains the descriptors.
  const Pcm *found = &head;
  assert(bank.lookup(second.slot, found) == Status::ok && !found);
  assert(q.finish(y, {found, second.due}) == Status::ok);
  assert(q.submit({0, 6}, c) == Status::busy);
  assert(bank.lookup(first.slot, found) == Status::ok);
  assert(q.finish(x, {found, first.due}) == Status::ok);
  assert(!next);
  assert(collect(q, a, 4, next) == Decision::hit && next == &head);
  assert(q.submit({0, 6}, c) == Status::accepted);
  assert(q.fail(x) == Status::stale);
  assert(collect(q, b, 5, next) == Decision::silent && !next);
  assert(q.start(first, x) == Status::ok);
  assert(collect(q, c, 6, next) == Decision::waiting && !next);
  assert(bank.lookup(first.slot, found) == Status::ok);
  assert(q.finish(x, {found, first.due}) == Status::ok);
  assert(collect(q, c, 7, next) == Decision::late && !next);
  assert(q.submit({9, 8}, a) == Status::accepted);
  assert(q.start(first, x) == Status::ok);
  assert(bank.lookup(first.slot, found) == Status::invalid && found == &head);
  assert(q.fail(x) == Status::ok);
  assert(collect(q, a, 8, next) == Decision::error && !next);
  assert(q.start(first, x) == Status::idle);
  std::printf("cut=%u gain=%.2f cycles=%u level=%zu routes=%zu ticket=%zu hit "
              "silence late busy failure ok\n",
              frame, level.get(), conversion.cycles, sizeof level, sizeof q,
              sizeof a);
}
