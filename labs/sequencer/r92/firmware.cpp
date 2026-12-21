// An offline link target, never installed. One shared graph, one transport,
// a single optional sink and a detached editable copy. No device I/O.
#include "relay.hpp"

namespace relay {
Rig rig;
Recorder memory;
Phrase kept;
mini::MemoryState receiver;
volatile unsigned result;

unsigned test() {
  if (!capture(rig, Config{}, &memory)) return 1;
  auto w = memory.keepEight(kept);
  if (w.status != mini::Recovery::Ready || w.rows != 68 || w.begin.frame != cut || w.end.frame != end)
    return 2;
  auto note = *kept.take.row(4);
  note.event.frame += 480;
  note.event.message.b = 112;
  if (!kept.take.update(note.id, note.event)) return 3;
  receiver = kept.opening;
  unsigned emitted = 0;
  bool changed = false;
  for (mini::Frame f = 0; f < kept.take.length(); f += 48)
    kept.replay(f, f + 48, [&](mini::Frame offset, mini::Id id, mini::Midi m) {
      if (id == 5 && f + offset == 17893 && m.b == 112) changed = true;
      receiver.observe(mini::Gesture::midi({cut + f + offset, 0, m, mini::Port::Direct, 0, id}));
      ++emitted;
    });
  if (!changed || !receiver.complete() || emitted != w.rows || receiver.held.count != 2) return 4;
  return 0;
}
} // namespace relay
int main() {
  relay::result = relay::test();
  return relay::result;
}
