#include "learned.hpp"
#include "transport.hpp"
#include <emscripten/emscripten.h>

#define API extern "C" EMSCRIPTEN_KEEPALIVE
namespace {
using namespace rehearsal;
Band band;
Clip user = learned;
enum Mode { Story, Learn, PlayD, PlayA };
Mode mode = Story;
bool prepared = false, activeRig = false, pressed = false;
int16_t audio[96 * 25]{};
unsigned generation = 0, releaseAt = 0;
void prepare() {
  if (prepared) return;
  prepared = true;
  band.startBlock();
  if (band.changed) {
    user = band.motion.saved();
    ++generation;
  }
  if (mode == Learn && band.rig.frame == 144000) band.rig.tap(85);
}
void emit() {
  if (mode == Story)
    band.block(Run::Drop);
  else {
    prepare();
    if (releaseAt && band.rig.frame >= releaseAt) {
      band.rig.send(0, 128, 62, 0);
      releaseAt = 0;
    }
    band.audio();
    prepared = false;
  }
}
} // namespace

API void start(int kind) {
  band.~Band();
  new (&band) Band();
  mode = (kind >= 0 && kind <= 3) ? Mode(kind) : Story;
  activeRig = true;
  prepared = pressed = false;
  releaseAt = 0;
  if (mode != Story) {
    if (mode == PlayD) {
      band.rig.tap(81);
      band.rig.tap(85);
    }
    band.motion.load(user);
    band.motion.recall();
    prepare();
    if (mode == Learn) band.motion.learn(browser);
  }
}
API void stopNow() {
  if (activeRig) band.stop();
  activeRig = false;
}
API void restoreClip() {
  if (!activeRig) {
    user = learned;
    generation = 0;
  }
}
API const Byte *download() {
  return &user.lane[0][0];
}
API int16_t *chunk(unsigned count) {
  if (!activeRig || !count || count > 25 || (mode == Story && band.rig.frame + 48 * count > end))
    return nullptr;
  for (unsigned i = 0; i < count; ++i) {
    emit();
    std::memcpy(audio + i * 96, band.rig.pcm, sizeof band.rig.pcm);
  }
  return audio;
}
// Seek the guided demonstration by deterministic replay from a fresh rig.
// No skipped control ever gets injected into a running take.
API void rehearse(unsigned f) {
  start(Story);
  while (band.rig.frame <= f && band.rig.frame < end)
    emit();
}
API void command(unsigned id, int value) {
  if (!activeRig || mode == Story) return;
  if (id == 4) {
    band.disconnect();
    return;
  }
  prepare();
  if (id < 2) band.turn(band.motion.owner() ? browser : panel, id ? 6 : 1, value);
  if (id == 2 && !band.motion.owner()) band.motion.reverse(value);
  if (id == 3 && !band.motion.owner()) band.motion.recall();
  if (id == 5 && pressed != bool(value)) {
    pressed = bool(value);
    if (pressed) {
      band.rig.send(0, 144, 62, 84);
      band.rig.send(0, 176, 64, 127);
      // Give the tap an attack before key-up, even on a sequencer onset.
      releaseAt = band.rig.frame + 960;
    } else {
      if (releaseAt) band.rig.send(0, 128, 62, 0);
      releaseAt = 0;
      band.rig.send(0, 176, 64, 0);
    }
  }
}
API int cell(unsigned lane, unsigned step, unsigned layer) {
  if (lane >= 2 || step >= steps) return -1;
  auto &m = band.motion;
  const Clip &clip = layer == 1 ? m.draft() : layer == 2 ? user : m.revision() ? m.saved() : learned;
  if (layer == 1 && !m.owner()) return -1;
  auto x = clip.lane[lane][step];
  return x == absent ? -1 : int(x);
}
API int note(unsigned step) {
  if (step >= steps) return -1;
  auto n = band.m.song.clip[2][band.m.seq.head(2).slot].steps[step];
  return n.vel ? n.key : -1;
}
API unsigned readState(unsigned id) {
  auto &m = band.motion;
  switch (id) {
  case 0:
    return band.rig.frame;
  case 1:
    return band.reed.tone;
  case 2:
    return band.reed.x;
  case 3:
    return m.enabled();
  case 4:
    return m.reversed();
  case 5:
    return m.owner();
  case 6:
    return m.revision();
  case 7:
    return band.connected;
  case 8:
    return band.held(0) != nullptr;
  case 9:
    return band.rig.attacks;
  case 10:
    return band.m.seq.head(2).slot;
  case 11:
    return band.rig.hash;
  case 12:
    return band.noteHash;
  case 13:
    return band.captured;
  case 14:
    return band.m.drops;
  case 15:
    return band.touched;
  case 16:
    return generation;
  case 17:
    return band.m.pedal[0];
  case 18:
    return band.m.seq.transport().playing;
  default:
    return 0;
  }
}
