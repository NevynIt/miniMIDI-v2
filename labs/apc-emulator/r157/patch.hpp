#pragma once
#include "apc.hpp"
#include "graph.hpp" // optional R158

namespace apc {
// Use Panel for BOTH raw APC roles so the keybed reaches held-step gestures.
// Generic keyboards keep their normal R158 Keys roles. Calling play() or
// applying an edit from inside Graph::receive would re-enter its writer.
// Defer one input until the caller returns from receive/detach, then drain.
struct Link {
  Surface &surface;
  r158::Key keys, panel;
  Lamps lamps{};
  int cable = -1;
  r158::Event pending{};
  bool lost = false;

  bool owns(r158::Key key) const { return key == keys || key == panel; }
  bool stage(r158::Key key, const r158::Event &event) {
    if (!owns(key) || cable >= 0 || lost)
      return false;
    cable = key == panel;
    pending = event;
    return true;
  }
  void retire(r158::Key key, Frame f) {
    if (!owns(key))
      return;
    lost = true;
    cable = -1;
    pending.time = f;
    lamps.reset();
  }
  bool drain() {
    if (lost) {
      lost = false;
      return !surface.connected() || surface.disconnect(pending.time);
    }
    if (cable < 0)
      return true;
    int port = cable;
    cable = -1;
    return surface.input(pending.time, port, pending.status, pending.a,
                         pending.b);
  }
  unsigned paint(r158::Graph &graph, r158::Ticket destination, Frame f,
                 Feedback &image, unsigned budget = 55) {
    if (destination.key != panel || !surface.feedback(f, image))
      return 0;
    return lamps.flush(
        image,
        [&](const auto &b) {
          return graph.feedback(destination, {f, b[1], b[2], b[3]}) ==
                 r158::Code::Ok;
        },
        budget);
  }
};
} // namespace apc
