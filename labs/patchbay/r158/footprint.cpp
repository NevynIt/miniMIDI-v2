// Object only. Keep the public functions present, without any board dependencies.
#include "adapters.hpp"
#include "project.hpp"
using namespace r158;
extern "C" {
Graph patchbay{};
Graph::Audio buffers{};
Project staged{};
Byte section[maxBytes]{};
Decoder decoder{};
Code attach(Info info, IO io, Ticket &ticket) { return patchbay.attach(info, io, ticket); }
Code detach(Ticket t, Frame f) { return patchbay.detach(t, f); }
Code serial(Ticket t, Frame f, Byte b) { return decoder.feed(patchbay, t, f, b); }
Code packetIn(Ticket t, Frame f, Byte cable, Byte (&data)[4]) {
  return incoming(patchbay, t, cable, f, data);
}
bool packetOut(Byte c, Event e, Byte (&data)[4]) { return packet(c, e, data); }
Code play(Byte slot, Event e) { return patchbay.play(slot, e); }
Code feedback(Ticket t, Event e) { return patchbay.feedback(t, e); }
void query(Key k, View &v) { v = patchbay.view(k); }
Code mute(Frame f, bool on) { return on ? patchbay.panic(f) : patchbay.resume(f); }
Code audio(Frame f, unsigned n) { return patchbay.render(f, n, buffers); }
Code file(unsigned i, bool wr, uint32_t offset, unsigned n) {
  if (n > maxBytes)
    return Code::Invalid;
  return patchbay.access(patchbay.storage(i), wr, offset, section, n);
}
unsigned encode() { return save(patchbay.patch(), section, maxBytes); }
Code decode(unsigned n) {
  auto status = load(section, n, staged);
  return status == Code::Ok ? patchbay.apply(staged) : status;
}
}
