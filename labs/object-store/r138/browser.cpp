#include "model.hpp"
#include "phrase.hpp"
using namespace files;
static Client app;
static Phrase phrase;
static int16_t pcm[76800 * 2];
static uint8_t bytes[tide::bytes + tide::small];
extern "C" uint8_t *fixture138() { return bytes; }
extern "C" int16_t *audio138() { return pcm; }
static bool demo(Model &m) {
  auto &v = app.v;
  if (!m.start() || !v.mount(m) || !m.lock.audit(v, true))
    return false;
  v.detach();
  m.writing = true;
  bool saved = app.run(m, 6, false, &m.lock);
  m.writing = false;
  if (!saved || !app.run(m, 7, false) || !app.run(m, 0, false) || !v.mount(m))
    return false;
  File f;
  for (unsigned i = 0; i < 2; ++i) {
    auto *out = bytes + (i ? tide::bytes : 0);
    unsigned size = i ? tide::small : tide::bytes;
    if (!v.open(f, i ? tide::patch : tide::wave) || f.size() != size ||
        !v.at(f, 0, out, size) || !v.close(f))
      return false;
  }
  size_t n = 0;
  bool played = phrase.play(v, [&](const void *p, size_t count) {
    if (n + count <= sizeof pcm)
      memcpy(reinterpret_cast<uint8_t *>(pcm) + n, p, count);
    n += count;
  });
  return played && n == sizeof pcm && phrase.crc == 0xd0b8ddb6;
}
extern "C" unsigned demo138(int sd) {
  Model m;
  m.init(sd != 0);
  bool ok = demo(m);
  app.v.detach();
  m.stop();
  return ok ? phrase.crc : 0;
}
