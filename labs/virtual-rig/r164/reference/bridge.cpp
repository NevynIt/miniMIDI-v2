// Optional browser ABI. Two immutable input banks permit transactional swaps.
// Embedded adapters use Player directly and supply their own media callbacks.
#include "player.hpp"
#include <new>
using namespace mm164;
namespace {
struct Instance {
  alignas(Player) Byte state[sizeof(Player)];
  Byte image[600000];
  Player *p = nullptr;
  Ticket tickets[6]{};
  void reset() {
    if (p)
      p->~Player();
    p = new (state) Player();
    for (auto &t : tickets)
      t = {};
  }
} banks[2];
int indexNow = 0;
Player *livePlayer() { return banks[indexNow].p; }
short buffer[4096];
apc::Feedback feedback;
const char *reason = "";
bool ready() { return livePlayer() != nullptr; }
} // namespace
extern "C" {
Byte *staging() { return banks[1 - indexNow].image; }
const char *message() { return reason ? reason : ""; }
// Pass zero for a fresh local player. A failed candidate leaves the old one playing.
int openProject(unsigned bytes) {
  auto &next = banks[1 - indexNow];
  next.reset();
  if (bytes > sizeof next.image) {
    reason = "project too large";
    return 0;
  }
  if (bytes && !next.p->open(mm161::Source::bytes(next.image, bytes))) {
    reason = next.p->error;
    return 0;
  }
  if (ready())
    livePlayer()->panic();
  indexNow = 1 - indexNow;
  reason = "";
  return 1;
}
unsigned exportProject() {
  if (!ready())
    return 0;
  auto &x = *livePlayer();
  return x.save(mm161::Sink::bytes(staging(), sizeof banks[0].image), x.project.version() + 1);
}
unsigned connectPort(unsigned role) {
  if (!ready() || role < 101 || role > 106)
    return 0;
  auto &t = banks[indexNow].tickets[role - 101];
  if (t.generation || livePlayer()->attach(role, t) != Code::Ok)
    return 0;
  return t.generation;
}
int disconnectPort(unsigned role, unsigned ticket) {
  if (!ready() || role < 101 || role > 106 || livePlayer()->detach({role, ticket}) != Code::Ok)
    return 0;
  banks[indexNow].tickets[role - 101] = {};
  return 1;
}
int midi(unsigned role, unsigned ticket, unsigned s, unsigned n, unsigned v) {
  if (!ready() || s > 255 || n > 127 || v > 127)
    return 0;
  auto &x = *livePlayer();
  x.clearError();
  auto rc = x.receive({role, ticket}, s, n, v);
  reason = rc != Code::Ok ? r158::reason(rc) : x.error;
  return rc == Code::Ok && x.good();
}
int selectSound(unsigned s, int program) {
  if (!ready() || !s || s > 16 || program > 6 || program < -2)
    return 0;
  auto &x = *livePlayer();
  x.clearError();
  auto rc = program == -2   ? x.disable(s)
            : program == -1 ? x.activate(s)
                            : x.program(s, Sound(program));
  reason = x.error;
  return rc == Status::ok;
}
int command(unsigned action, int value) {
  if (!ready())
    return 0;
  auto &x = *livePlayer();
  switch (action) {
  case 0:
    x.enabled = value != 0;
    return 1;
  case 1:
    x.panic();
    return 1;
  case 2:
    return x.resume();
  case 3:
    if (x.graph.muted())
      return 0;
    if (value)
      x.song.play();
    else
      x.song.stop();
    return 1;
  case 4:
    if (value < 0 || value > 3)
      return 0;
    x.clearError();
    x.streams(value);
    reason = x.error;
    return x.good();
  case 5:
    if (!value) {
      x.tape.stop();
      return 1;
    }
    return !x.graph.muted() && x.tape.play() == mm160::Status::ok;
  case 6:
    return value >= 0 && value < 32 && bool(x.song.seek(value * mini::step));
  }
  return 0;
}
unsigned state(unsigned field) {
  if (!ready())
    return 0;
  auto &x = *livePlayer();
  switch (field) {
  case 0:
    return x.graph.patch().enabled;
  case 1:
    return x.song.transport().playing;
  case 2:
    return x.set.song.master;
  case 3:
    return x.rack.demand().voices;
  case 4:
    return x.graph.muted();
  case 5:
    return x.tape.take();
  case 6:
    return unsigned(x.frame());
  case 7:
    return x.rack.demand().pages;
  }
  return 0;
}
unsigned positionOf(unsigned track, unsigned width) {
  if (!ready() || track >= 8)
    return 0;
  auto h = mm160::position(livePlayer()->song, track);
  return h.step | (h.window(width, 0) << 8) | (h.beat << 16) | (unsigned(h.playing) << 24);
}
Byte *paint(unsigned view) {
  if (!ready() || !livePlayer()->feedback(view, feedback))
    return nullptr;
  static_assert(sizeof feedback == 293);
  return reinterpret_cast<Byte *>(&feedback);
}
short *renderBlock(unsigned n) {
  if (!ready() || !n || n > 2048)
    return nullptr;
  if (!livePlayer()->render(buffer, n))
    reason = livePlayer()->error;
  return buffer;
}
}
