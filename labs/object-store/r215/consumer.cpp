#include "async215.h"
#include <cassert>
#include <cstdio>
#include <thread>
alignas(64) static mm_cell pool[AQ_DEPTH];
static aq_queue queue;
constexpr unsigned count = 100000;
// Host-only stress loop. Firmware callers would return to the scheduler on
// BUSY.
int main() {
  mm_arena a;
  assert(mm_init(&a, pool, AQ_DEPTH) && aq_init(&queue, &a));
  std::thread worker([] {
    aq_token old{};
    for (unsigned i = 1; i <= count;) {
      aq_job j;
      if (aq_take(&queue, &j) == AQ_BUSY) {
        std::this_thread::yield();
        continue;
      }
      assert(j.request.session == i && j.request.offset == i * 64);
      if (old.generation)
        assert(aq_finish(&queue, old, 64) == AQ_ERROR);
      for (unsigned k = 0; k < 64; k++)
        j.data[k] = (unsigned char)(i + k);
      old = j.token;
      assert(aq_finish(&queue, j.token, 64) == AQ_ACCEPTED);
      ++i;
    }
  });
  aq_token tokens[AQ_DEPTH]{};
  unsigned sent = 0, done = 0;
  while (done < count) {
    if (sent < count) {
      aq_token t;
      unsigned i = sent + 1;
      auto v = aq_submit(&queue, {i, 1, i * 64, 64}, nullptr, &t);
      assert(v == AQ_BUSY || v == AQ_ACCEPTED);
      if (v == AQ_ACCEPTED) {
        if (i % 7 == 0)
          assert(aq_cancel(&queue, t) == AQ_ACCEPTED);
        tokens[sent++ % AQ_DEPTH] = t;
      }
    }
    if (done == sent)
      continue;
    auto t = tokens[done % AQ_DEPTH];
    aq_range r;
    auto v = aq_poll(&queue, t, &r);
    if (v == AQ_BUSY) {
      assert(!r.data && !r.length);
      std::this_thread::yield();
      continue;
    }
    unsigned i = ++done;
    if (i % 7 == 0)
      assert(v == AQ_CANCELLED && !r.data);
    else {
      assert(v == AQ_READY && r.length == 64 && r.session == i &&
             r.offset == i * 64);
      for (unsigned k = 0; k < 64; k++)
        assert(r.data[k] == (unsigned char)(i + k));
    }
    assert(aq_retire(&queue, t) == AQ_ACCEPTED);
  }
  worker.join();
  puts("PASS C++ two owners 100000 requests, 14285 cancellations");
}
