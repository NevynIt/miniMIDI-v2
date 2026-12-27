#pragma once
#include "rig.hpp"

namespace pizero {
// Run the same score of gestures on the live player. Absolute driver time
// continues across the demonstration. Never seek the USB clock backwards.
struct Concert {
  enum Action {
    Start,
    Enable,
    Note,
    Connect,
    Load,
    Raw,
    Patch,
    Follow,
    Paint,
    Edit,
    Jump,
    Browse,
    Record,
    End,
    Print,
    StopScore,
    Free,
    Dub,
    Loop,
    Recover,
    Refuse,
    Unplug,
    Retry,
    Panic,
    Resume,
    Exchange
  };
  struct Step {
    unsigned at;
    Action op;
    unsigned i = 0, j = 0, k = 0, l = 0;
  };
  Frame origin{};
  unsigned index{};
  bool running{};
  Ticket simulated[6]{};

  void begin(Player &p) {
    origin = p.frame();
    index = 0;
    running = true;
  }
  void finish(Player &p) {
    for (auto &t : simulated)
      if (t.generation) {
        p.detach(t);
        t = {};
      }
    running = false;
  }
  bool apply(Rig &r, Step step) {
    using namespace mm164;
    using Tape = mm160::Status;
    auto &p = r.p;
    auto [at, op, i, j, k, l] = step;
    auto input = [&](Key id) {
      return simulated[id - 101].generation ? simulated[id - 101] : r.tickets[id - 101];
    };
    auto send = [&](Key id, Byte status, Byte n, Byte v) {
      return p.receive(input(id), status, n, v) == Code::Ok;
    };
    auto tap = [&](Key id, Byte n) { return send(id, 144, n, 127) && send(id, 128, n, 0); };
    auto page = [&](Key id, int n) { return tap(id, 98) && tap(id, live::coord(n)); };
    switch (op) {
    case Start:
    case Enable:
      return p.enabled;
    case Note:
      return p.play(i, j, k, l);
    case Connect:
      for (unsigned a = 0; a < 6; a++)
        if (!r.tickets[a].generation && p.attach(101 + a, simulated[a]) != Code::Ok)
          return false;
      return true;
    case Load:
      return p.activate(i) == mm159::Status::ok;
    case Raw:
      return send(i, j, k, l);
    case Patch:
      return page(APanel, 12) && tap(APanel, live::coord(9)) && tap(APanel, 0) &&
             page(BPanel, live::Device) && tap(BPanel, live::coord(10));
    case Follow:
      return page(APanel, live::Steps) && page(BPanel, live::Detail) && tap(APanel, 6) &&
             tap(APanel, 91);
    case Paint: {
      apc::Feedback f;
      return mm160::position(p.song, 2).step + 1 == i && p.feedback(0, f) && p.feedback(1, f);
    }
    case Edit:
      return send(AKeys, 144, i, 117) && send(APanel, 128, 10, 0) && send(AKeys, 128, i, 0);
    case Jump:
      return bool(p.song.seek(mini::step * (i - 1)));
    case Browse:
      return tap(APanel, 81) && tap(APanel, 5);
    case Record:
      p.song.play();
      return bool(p.song.overdub(2));
    case End:
      p.song.endTake();
      p.song.stop();
      return true;
    case Print:
      if (!p.streams(3) || p.tape.record(1, 48000) != Tape::ok)
        return false;
      p.song.play();
      return true;
    case StopScore:
      p.song.stop();
      return true;
    case Free:
      p.song.stop();
      if (!p.streams(0))
        return false;
      for (auto s : {1, 2, 10})
        if (p.disable(s) != mm159::Status::ok)
          return false;
      return true;
    case Dub:
      return p.program(3, Sound::Velvet) == mm159::Status::ok && p.tape.overdub(2) == Tape::ok;
    case Loop:
      return p.disable(3) == mm159::Status::ok;
    case Recover:
      p.tape.stop();
      for (auto s : {1, 2, 10})
        if (p.activate(s) != mm159::Status::ok)
          return false;
      return true;
    case Refuse:
      if (p.activate(3) != mm159::Status::ok || p.disable(3) != mm159::Status::ok)
        return false;
      p.clearError();
      return true;
    case Unplug: {
      if (p.detach(input(KeysRole)) != Code::Ok)
        return false;
      simulated[0] = {};
      r.tickets[0] = {};
      return true;
    }
    case Retry:
      if (p.disable(2) != mm159::Status::ok || p.activate(3) != mm159::Status::ok)
        return false;
      if (r.io.connected)
        r.change(Native, r163::Change::Attach);
      else if (p.attach(KeysRole, simulated[0]) != Code::Ok)
        return false;
      return input(KeysRole).generation;
    case Panic:
      p.panic();
      return true;
    case Resume:
      return p.resume();
    case Exchange:
      if (!p.streams(3))
        return false;
      finish(p);
      return true;
    }
    return false;
  }
  bool tick(Rig &r) {
    static constexpr Step steps[] = {
#define X(...) {__VA_ARGS__},
#include "actions.inc"
#undef X
    };
    unsigned left = 48;
    while (left) {
      unsigned n = left;
      if (running) {
        auto pos = r.p.frame() - origin;
        auto step = steps[index];
        if (pos > step.at)
          return false;
        if (pos == step.at) {
          ++index;
          if (!apply(r, step))
            return false;
          continue;
        }
        n = std::min(n, unsigned(step.at - pos));
      }
      if (!r.render(n))
        return false;
      left -= n;
    }
    return true;
  }
};
} // namespace pizero
