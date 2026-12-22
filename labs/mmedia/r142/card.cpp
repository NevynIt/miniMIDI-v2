// Disposable RAM block images only. Keep the original stage and writer checks
// intact. A separate synthetic provider grants new-file writes for R142.
#include "card.hpp"
#include "model.hpp"
#include "score.hpp"
using namespace r142;
struct Image : Model {
  unsigned cut = 0, writes142 = 0;
  unsigned cancelAt = 0;
  bool pump() override {
    return (!cancelAt || writes142 < cancelAt) && Model::pump();
  }
  bool put(uint32_t l, const uint8_t *p, unsigned n) override {
    if (!writable() || l >= capacity || n > capacity - l)
      return false;
    for (; n; n--, l++, p += 512) {
      if (++writes142 == cut)
        return false;
      memcpy(map[l].data(), p, 512);
    }
    return true;
  }
};
static Card card;
static void checkCard(bool sd) {
  Model original;
  original.init(sd);
  assert(original.start() && audit(original, true));
  original.writing = true;
  run(original, 6, false);
  original.writing = false;
  Image image;
  image.init(sd);
  image.map = original.map;
  auto &v = app.v;
  assert(image.start() && v.mount(image) && card.source(v));
  assert(!card.prepare(v, 1));
  v.detach();
  image.writing = true;
  image.cancelAt = 30;
  assert(v.mount(image, true) && !card.prepare(v, 3) && image.cancelled);
  v.detach();
  image.writing = false;
  image.cancelAt = 0;
  assert(image.start() && v.mount(image) && !card.verify(v, 3) &&
         card.source(v));
  v.detach();
  image.map = original.map;
  image.writes142 = 0;
  image.writing = true;
  image.cut = 10;
  assert(v.mount(image, true) && !card.prepare(v, 1) && image.writes142 == 10);
  v.detach();
  image.writing = false;
  assert(v.mount(image) && !card.verify(v, 1) && card.source(v));
  v.detach();
  image.map = original.map;
  image.writing = true;
  assert(v.mount(image, true) && card.prepare(v, 2) && !v.handles);
  assert(card.readBytes == 8 * (tide::bytes - 512) &&
         card.sentBytes == estimate());
  v.detach();
  image.writing = false;
  assert(v.mount(image) && card.verify(v, 2) && card.source(v));
  static files::Sampler stream;
  static r134::Reader reader;
  static r134::Slot slot;
  assert(stream.bind(v));
  for (unsigned i = waveCount; i < fileCount; i++) {
    assert(card.pathFor(2, i));
    assert(slot.prepare(reader, stream.io(), card.path, 0, 1) ==
           r134::Error::ok);
    assert(!slot.s.warnings);
    for (unsigned k = 36; k <= 90; k++) {
      slot.player.note(k, 60);
      assert(slot.player.active() == 1);
      slot.player.silence();
    }
  }
  assert(stream.close());
  v.detach();
  image.writing = true;
  unsigned prior = image.writes142;
  assert(v.mount(image, true) && !card.prepare(v, 2) &&
         image.writes142 == prior);
  v.detach();
  image.writing = false;
  assert(v.mount(image) && card.verify(v, 2));
  v.detach();
  printf("FAT%u matched all outputs and original, 55 keys x 5 patches, "
         "duplicate and interrupted sets refused, Card host bytes %zu\n",
         sd ? 32 : 16, sizeof(Card));
}
int main() {
  unsigned writes = 0;
  auto source = [](unsigned at, uint8_t *d, unsigned n) {
    return tide::generate(false, at, d, n);
  };
  auto shortWrite = [&](const uint8_t *, unsigned n) {
    unsigned sent = n - (++writes == 3 ? 1 : 0);
    return sent == n;
  };
  assert(!prepareFile(card.work, 1, source, shortWrite, [] { return true; }) &&
         writes == 3);
  checkCard(false);
  checkCard(true);
}
