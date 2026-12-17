// Freestanding entry points for the offline browser edition. The JS audio
// callback supplies exactly the same stereo PCM and 64-frame clock as a board.
#include "protocol.hpp"
#include <emscripten/emscripten.h>

namespace {
using namespace ferry;
Rig rig;
Frame input[samples]{}, output[samples]{};
Snapshot view;
Event pending[patchbay::maxEvents]{};
unsigned count = 0, notes[2]{};
char command[80], reply[replySize];
void logNote(int port, Event e) {
  if (e.attack())
    notes[port] = ((notes[port] + 256) & ~255u) | e.a;
}
} // namespace
extern "C" {
#define WEB EMSCRIPTEN_KEEPALIVE
WEB int ferry_init() { return rig.init(); }
WEB Frame *ferry_in() { return input; }
WEB Frame *ferry_out() { return output; }
WEB char *ferry_line() { return command; }
WEB uint32_t ferry_notes(unsigned port) { return notes[port & 1]; }
WEB int ferry_command() {
  Event note{};
  if (keyCommand(command, note)) {
    if (count == patchbay::maxEvents)
      return 0;
    if (!rig.engine.muted())
      pending[count++] = note;
    return 1;
  }
  Edit edit{};
  if (!parse(command, edit))
    return 0;
  if (edit.op == Panic)
    count = 0;
  return rig.edit(edit);
}
WEB int ferry_tick() {
  bool ok = rig.render(input, output, pending, count, logNote);
  count = 0;
  ++view.blocks;
  if (!ok)
    ++view.faults;
  return ok;
}
WEB const char *ferry_status() {
  view.show = rig.status();
  reply[statusLine(reply, view)] = 0;
  return reply;
}
}
