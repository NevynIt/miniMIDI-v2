// Standalone WASM rehearsal. The Pico and the browser feed the same 48/64
// frame bridge. Audio and commands run together on the AudioWorklet thread.
#include "engine.hpp"

namespace {
train::Engine player;
train::Stereo block[64];
char line[192], reply[1024];
} // namespace

extern "C" {
char *start_train() {
  player.music.load(1, true);
  return line;
}
const char *request_train() {
  if (!std::strcmp(line, "status"))
    player.music.status(reply, sizeof reply, 0, 0, 0, 0, player.overflow, 0);
  else
    player.music.dispatch(line, reply, sizeof reply);
  return reply;
}
const train::Stereo *render_train() {
  while (!player.ready())
    player.tick();
  player.render(block);
  return block;
}
}
