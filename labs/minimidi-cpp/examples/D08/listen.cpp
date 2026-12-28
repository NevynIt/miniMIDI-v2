#include "support.hpp"
using namespace rehearsal;

namespace {
float audio[96000];
unsigned played[4], decision;

// A synthetic twelve-step score. Each attack has its own short decay.
void sound(unsigned beat, unsigned step) {
  constexpr unsigned pitch[] = {5, 6, 8, 6, 5, 8, 9, 10, 10, 12, 15, 12};
  for (unsigned i = 0; i < 24000; ++i) {
    int phase = (i * pitch[step - 1]) & 1023;
    int tri = phase < 256 ? phase : phase < 768 ? 512 - phase : phase - 1024;
    float attack = i < 192 ? i / 192.f : 1.f;
    float fade = (23999 - i) / 24000.f;
    audio[beat * 24000 + i] = tri * (attack * fade * fade / 1024.f);
  }
}
} // namespace
extern "C" unsigned outcome() { return decision; }
extern "C" unsigned stepAt(unsigned beat) {
  return beat < 4 ? played[beat] : 0;
}
extern "C" float *render(unsigned mode) {
  if (mode > 2)
    return nullptr;
  Endpoint<hal::Controls<1>> pedal(1);
  Endpoint<ByteStream> remote(2);
  auto a = pedal.attach(), b = remote.attach();
  Peer foot(pedal), web(remote);
  Editor editor({1, 8});
  const auto observed = editor.revision();
  unsigned cursor = 0;
  for (unsigned beat = 0; beat < 4; ++beat) {
    if (beat == 1) {
      // The pedal still holds revision zero when a remote edit wins.
      if (mode == 1 &&
          (editor.submit(web, b, 1, observed, {1, 4}) != Result::queued ||
           editor.step<selectSpan>().result != Result::applied))
        return nullptr;
      Span requested = mode == 2 ? Span{12, 9} : Span{9, 12};
      if (editor.submit(foot, a, 1, observed, requested) != Result::queued)
        return nullptr;
    }
    if (beat == 2) {
      auto receipt = editor.step<selectSpan>();
      switch (receipt.result) {
      case Result::applied:
        decision = 0;
        break;
      case Result::stale:
        decision = 1;
        break;
      case Result::refused:
        decision = 2;
        break;
      default:
        return nullptr;
      }
    }
    cursor = advance(editor.read(), cursor);
    played[beat] = cursor;
    sound(beat, cursor);
  }
  if (!pedal.detach(a) || !remote.detach(b))
    return nullptr;
  return audio;
}
