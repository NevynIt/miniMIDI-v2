#pragma once
struct AudioQueue {
  int16_t pcm[8][96]{};
  unsigned last = ~0u;
  void push(unsigned k, const int16_t *s) {
    if (k - iso.consumed >= 8) {
      iso.muted = 1;
      return;
    }
    memcpy(pcm[k % 8], s, 192);
    __atomic_store_n(&iso.produced, k + 1, __ATOMIC_RELEASE);
  }
  template <class Send> void run(unsigned frame, Send send) {
    if (!iso.mode || iso.muted || last == frame)
      return;
    unsigned n = iso.consumed;
    unsigned depth = __atomic_load_n(&iso.produced, __ATOMIC_ACQUIRE) - n;
    if (!depth || (!n && depth < 2))
      return;
    if (n && ((frame - last) & 2047) > 2) {
      iso.muted = 1;
      return;
    }
    int result = send(pcm[n % 8]);
    if (result == -2)
      return;
    last = frame;
    if (result != 192)
      iso.muted = 1;
    else
      iso.consumed = n + 1;
  }
};
