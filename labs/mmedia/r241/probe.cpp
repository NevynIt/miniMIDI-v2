#include "media.hpp"
#include <emscripten/emscripten.h>
using namespace media241;
static B data[1048576];
static Score score;
static Asset asset;
static U details[4 + 256 * 6];
#define API extern "C" EMSCRIPTEN_KEEPALIVE
API B *input241() { return data; }
API U *report241() { return details; }
API U probe241(U n, U rate) {
  if (n > sizeof data)
    return unsigned(Status::limit);
  if (n >= 4 && !memcmp(data, "MThd", 4)) {
    auto e = midi({data, n}, rate, score);
    if (e != Status::ready)
      return unsigned(e);
    details[0] = 1;
    details[1] = score.count;
    details[2] = score.ppqn;
    details[3] = score.endTick;
    for (U i = 0; i < score.count; i++) {
      auto &x = score.entries[i];
      auto p = details + 4 + 6 * i;
      p[0] = x.tick;
      p[1] = U(x.frame);
      p[2] = U(x.frame >> 32);
      p[3] = x.tempo;
      p[4] = x.midi.status;
      p[5] = x.midi.a + 256u * x.midi.b;
    }
    return 0;
  }
  auto e = wave({data, n}, asset);
  if (e != Status::ready)
    return unsigned(e);
  details[0] = 2;
  details[1] = asset.view.frames;
  details[2] = asset.rate;
  details[3] = asset.view.channels;
  return 0;
}
API int sample241(U i) {
  return i < asset.view.frames
             ? unpack230(asset.view.data +
                             i * asset.view.channels * asset.view.width,
                         asset.view.width)
             : 0;
}
