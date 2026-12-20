// Object-only size probe. No SDK, transport, driver, runtime or firmware entry point.
#include "control.hpp"
using namespace sweep;
static_assert(sizeof(Values) == 6 && sizeof(Write) == 16 && sizeof(Inbox) == 136 &&
              sizeof(Linear) == 18);
extern "C" int deliver(Inbox *in, const Write *w, Frame base) { return in->push(*w, base); }
extern "C" void window(Inbox *in, Linear *l, Frame base, unsigned count, Values *out) {
  render(*in, *l, base, count, [out](unsigned i, Values v) { out[i] = v; });
}
