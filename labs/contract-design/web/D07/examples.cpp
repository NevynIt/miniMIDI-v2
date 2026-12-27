#include "support.hpp"
#include <cassert>
#include <cstdio>
using namespace preview;

void longLoop() {
  constexpr unsigned blocks = 15009;
  Mono loop(512, blocks * 64, true);
  assert(admit(loop, 8192, 120000, 96000, 33, 31));
  assert(!admit(loop, 8192, 120000, 96000, 34, 31));
  unsigned next = 0;
  auto fill = [&] {
    Transfer<Mono> t;
    assert(t.launch(loop) == Status::ok);
    auto &r = t.request;
    assert(r.offset == 512 + next * 64);
    for (unsigned i = 0; i < r.bytes / 64; ++i) {
      for (unsigned f = 0; f < 32; ++f)
        r.data[32 * i + f] = Sample(next);
      next = (next + 1) % blocks;
    }
    assert(t.retire(loop) == Status::ok);
  };
  fill();
  fill();
  fill();
  for (unsigned i = 0; i < blocks * 2 + 1; ++i) {
    unsigned pos = i % blocks;
    assert(loop.front() && loop.front()[0] == Sample(pos));
    assert(loop.advance());
    if (pos % 32 == 31 || pos == blocks - 1)
      fill();
  }
  loop.close();
  assert(loop.done());
}

void duplex() {
  Stereo src(0, 256 * 128);
  Take take(0, 256 * 64);
  Peaks peaks(0, 512);
  constexpr unsigned rate = 291000;
  assert(admit(src, 8192, 320000, rate, 32));
  assert(!admit(src, 8192, 320000, rate, 33));
  assert(!admit(take, 8192, 288000, rate, 16));
  assert(admit(take, 8192, 320000, rate, 32));
  assert(admit(peaks, 2048, 320000, rate, 32));
  Transfer<Stereo> read;
  Transfer<Take> write;
  auto complete = [&] {
    auto &r = read.request;
    for (unsigned i = 0; i < r.bytes / 4; ++i) {
      r.data[2 * i] = -32768;
      r.data[2 * i + 1] = 16384;
    }
    assert(read.retire(src) == Status::ok);
  };
  for (unsigned i = 0; i < 3; ++i) {
    assert(read.launch(src) == Status::ok);
    complete();
  }
  unsigned drained = 0;
  for (unsigned b = 0; b < 256; ++b) {
    // A delayed data token leaves four blocks of work to the current pages.
    if (b % 16 == 4 && src.pending())
      complete();
    if (b % 32 == 5 && take.pending()) {
      assert(write.request.offset == drained);
      for (unsigned i = 0; i < 1024; ++i)
        assert(write.request.data[i] == -8192);
      drained += write.request.bytes;
      assert(write.retire(take) == Status::ok);
    }
    auto in = src.front();
    auto out = take.front();
    assert(in && out && summarize(peaks, in));
    for (unsigned i = 0; i < 32; ++i)
      out[i] = (int(in[2 * i]) + in[2 * i + 1]) / 2;
    assert(take.advance() && src.advance());
    if (b % 16 == 15 && b <= 207)
      assert(read.launch(src) == Status::ok);
    if (b % 32 == 31)
      assert(write.launch(take) == Status::ok);
    if (b == 31)
      assert(src.pending() && take.pending());
  }
  assert(src.done() && write.request.offset == drained);
  assert(write.retire(take) == Status::ok && take.done() &&
         drained + 2048 == 16384);
  Transfer<Peaks> summary;
  assert(summary.launch(peaks) == Status::ok && summary.request.bytes == 512);
  for (unsigned i = 0; i < 256; ++i) {
    assert(summary.request.data[2 * i] == 255 &&
           summary.request.data[2 * i + 1] == 127);
  }
  assert(summary.retire(peaks) == Status::ok && peaks.done());
}

void interrupted() {
  struct Image {
    unsigned id;
  };
  const Image old{1}, fresh{2}, competing{3};
  Revision<Image> current;
  assert(current.publish(nullptr, old));
  auto pinned = current.get();
  Peaks broken(0, 512);
  Sample input[64]{};
  assert(summarize(broken, input));
  broken.close();
  Transfer<Peaks> t;
  assert(t.launch(broken) == Status::ok && t.request.bytes == 2);
  assert(broken.finish(t.echo, 1) == Status::failed && broken.failed());
  assert(current.get() == pinned && !broken.front());
  Peaks retry(0, 512);
  assert(summarize(retry, input));
  retry.close();
  Transfer<Peaks> ok;
  assert(ok.launch(retry) == Status::ok && ok.request.bytes == 2);
  assert(ok.request.data[0] == 0 && ok.request.data[1] == 0);
  assert(ok.retire(retry) == Status::ok && retry.done());
  assert(current.publish(pinned, fresh) && current.get() == &fresh &&
         pinned->id == 1);
  assert(!current.publish(pinned, competing));
  Mono absent(0, 2048);
  Transfer<Mono> missing;
  assert(missing.launch(absent) == Status::ok && !absent.front() &&
         !absent.advance());
  assert(absent.finish(missing.echo, 0) == Status::failed && !absent.ready());
}
void missedCue() {
  Mono candidate(0, 2048);
  Transfer<Mono> late;
  assert(late.launch(candidate) == Status::ok);
  assert(!candidate.ready());
  candidate.close();
  assert(candidate.pending() && !candidate.done());
  for (unsigned i = 0; i < 1024; ++i)
    late.request.data[i] = 17;
  assert(late.retire(candidate) == Status::ok && candidate.done() &&
         !candidate.front());

  Peaks blocked(0, 2048);
  Sample silence[64]{};
  Transfer<Peaks> stalled;
  for (unsigned b = 0; b < Peaks::capacity; ++b) {
    assert(summarize(blocked, silence));
    if (b == 255)
      assert(stalled.launch(blocked) == Status::ok);
  }
  assert(!summarize(blocked, silence) && blocked.pending());
  blocked.close();
  // Confirmed cancellation. Discard the private preview.
  assert(blocked.finish(stalled.echo, 0) == Status::failed && blocked.failed());
}
int main() {
  missedCue();
  longLoop();
  duplex();
  interrupted();
  std::printf("ok wraps=2 blocks=256 mono=%zu stereo=%zu take=%zu peaks=%zu "
              "revision=%zu\n",
              sizeof(Mono), sizeof(Stereo), sizeof(Take), sizeof(Peaks),
              sizeof(Revision<int>));
}
