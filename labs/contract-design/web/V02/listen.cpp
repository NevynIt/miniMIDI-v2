#include "voice.hpp"
using namespace voices;
using Mono = Job<Bank<1>>;
using Trio = Job<Bank<3>>;
using Eight = Job<Bank<8>>;
MINIMIDI_JOB_V1(one, Mono, pb)
MINIMIDI_JOB_V1(three, Trio, pb)
MINIMIDI_JOB_V1(eight, Eight, pb)

static Pcm audio[4500];
static Byte notes[4500][8];
extern "C" const Byte *history() { return notes[0]; }
template <unsigned N, unsigned W> const Pcm *play(Entry entry) {
  Dispatch<N, W> engine;
  Owner<N> owner;
  if (!engine.prepare())
    return nullptr;
  constexpr int keys[] = {48, 55, 60, 64, 67, 71, 74, 79};
  for (unsigned b = 0; b < 4500; b++) {
    MidiWindow midi{};
    unsigned beat = b % 1500;
    int shift = b < 1500 ? 0 : b < 3000 ? -3 : 2;
    auto note = [&](int k, Byte velocity) {
      return midi.append(0, {144, Byte(k + shift), velocity}) == Delivery::ok;
    };
    if (!beat)
      for (unsigned j = 0; j < N; j++)
        if (!note(keys[j], 52))
          return nullptr;
    if (beat == 600 && !note(76, 80))
      return nullptr;
    if (beat == 825 && !note(keys[0], 0))
      return nullptr;
    if (beat == 1200) {
      if (!note(76, 0))
        return nullptr;
      for (unsigned j = 1; j < N; j++)
        if (!note(keys[j], 0))
          return nullptr;
    }
    if (!owner.apply(midi) || !engine.run(entry, b, owner.action, audio[b]))
      return nullptr;
    owner.retire();
    for (unsigned j = 0; j < 8; j++) {
      notes[b][j] = 0;
      if (j < N && owner.slots.rank(j))
        notes[b][j] = owner.action[j].key | (owner.action[j].tail ? 128 : 0);
    }
  }
  engine.stop();
  return audio;
}
extern "C" const Pcm *render(unsigned n, unsigned batch) {
  if (n == 1)
    return play<1, 1>(one_pb);
  if (n == 3)
    return batch ? play<3, 3>(three_pb) : play<3, 1>(one_pb);
  if (n == 8)
    return batch ? play<8, 8>(eight_pb) : play<8, 1>(one_pb);
  return nullptr;
}
#ifdef HOST
#include <cstdio>
int main() {
  for (unsigned n = 1; n <= 8; n = n == 1 ? 3 : n == 3 ? 8 : 9) {
    for (int mode = 0; mode < 2; mode++) {
      auto p = render(n, mode);
      if (!p || fwrite(p, 64, 4500, stdout) != 4500 ||
          fwrite(notes, 8, 4500, stdout) != 4500)
        return 1;
    }
  }
}
#endif
