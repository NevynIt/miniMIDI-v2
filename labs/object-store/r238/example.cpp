// Test harness only. A host worker owns the file throughout the replay.
#include "file238.h"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <thread>
alignas(64) static mm_cell pool[4];
static st_store store;
static unsigned char expected[3244], window[2][2048];
int main() {
  mm_arena a;
  auto input = fopen("Wood.wav", "rb");
  assert(input &&
         fread(expected, 1, sizeof expected, input) == sizeof expected);
  assert(st_init(nullptr, nullptr) == false);
  assert(mm_init(&a, pool, 4) && st_init(&store, &a) &&
         st_mount(&store, ST_FILE, nullptr, sizeof expected, false));
  std::atomic<bool> done{false};
  std::thread worker([&] {
    while (!done.load()) {
      if (!st_worker(&store, st_stdio, input))
        std::this_thread::yield();
    }
  });
  for (unsigned i = 0; i < 1000; i++) {
    st_stream cursor = {store.session, 0, false};
    aq_token tickets[2];
    for (unsigned j = 0; j < 2; j++)
      assert(st_next(&store, &cursor, window[j], 2048, j ? 1196 : 2048,
                     tickets + j) == AQ_ACCEPTED);
    unsigned n = 0;
    // The harness drives separate scheduling turns. No loop in the PB callback.
    while (n < 2) {
      st_action step = st_step(&store);
      aq_range r;
      auto v = st_poll(&store, tickets[n], &r);
      if (v == AQ_BUSY) {
        assert(!r.data && !r.length);
        if (step == ST_PENDING)
          std::this_thread::yield();
        continue;
      }
      assert(v == AQ_READY && r.offset == n * 2048 &&
             r.length == (n ? 1196 : 2048));
      assert(!memcmp(expected + r.offset, r.data, r.length));
      assert(st_retire(&store, tickets[n]) == AQ_ACCEPTED);
      n++;
    }
  }
  done = true;
  worker.join();
  st_remove(&store);
  assert(!fclose(input));
  puts("PASS C++ worker 1000 exact Wood.wav passes / 2000 spans");
}
