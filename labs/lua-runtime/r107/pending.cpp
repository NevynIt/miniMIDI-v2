// Integration check for the optional console. Use the already-published
// R118 phrase fixture while the panel is in Home, poised over pad two.
#include "mailbox.hpp"
#include "rig.hpp"
#include <cassert>

static test::Rig r;
int main() {
  using namespace r118;
  r.tap(98);
  assert(r.p.page == live::Home);
  unsigned edits = r.player.musicalEdits;
  auto stock = r.m.song, expected = r.player.sets.spare;
  r117::Boots roster{{301, 402, 517, 616}};
  r117::Rack rack(roster);
  Console console(r.m, rack, true);
  Mailbox queue;
  queue.session(701);
  char line[160];
  int seen = 0;
  for (unsigned k = 3200; k <= 4000; ++k) {
    if (k < 3206) {
      Command command;
      assert(std::fgets(line, sizeof line, stdin));
      assert(decode(line, std::strcspn(line, "\r\n"), command));
      assert(queue.post(command));
    }
    if (k == 3999) {
      assert(console.receipt().code == Code::ready);
      r.send(1, 144, 1, 127);
      assert(r.player.sets.active == r107::Set::Afterglow && r.player.musicalEdits != edits);
    }
    if (edits != r.player.musicalEdits) {
      edits = r.player.musicalEdits;
      console.changed();
    }
    rack.begin(k, roster);
    queue.step(console, k, r.player.showing);
    Reply reply;
    if (queue.take(reply, 156)) ++seen;
    r.render();
  }
  assert(seen == 6 && console.receipt().code == Code::stale && console.revision() == 2);
  assert(!memcmp(&expected, &r.m.song, sizeof expected));
  assert(!memcmp(&stock, &r.player.sets.spare, sizeof stock));
  r.send(1, 128, 1, 0);
  std::puts(
      "R107 + M1 · Stock phrase ready, Home pad 2 at block 3999, stale at 4000, both songs intact.");
}
