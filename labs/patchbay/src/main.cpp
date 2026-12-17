#include "patchbay/studio.hpp"
#include <iostream>
#include <sstream>
#include <fstream>
#include <iomanip>
#include <cmath>
#include <memory>
#include <string>
#include <algorithm>
using namespace studio;
namespace {
void little(std::ostream &o, unsigned w, int n = 4) {
  while (n--) {
    o.put(char(w & 255));
    w >>= 8;
  }
}
bool render(Panel &s, const std::string &filename, int blocks, bool raw = false,
            bool perform = false) {
  std::ofstream out(filename, std::ios::binary);
  if (!out || blocks < 1 || blocks > 225000)
    return false;
  if (!raw) {
    unsigned bytes = unsigned(blocks) * 128 * 4;
    out.write("RIFF", 4);
    little(out, bytes + 36);
    out.write("WAVEfmt ", 8);
    little(out, 16);
    little(out, 1, 2);
    little(out, 2, 2);
    little(out, rate);
    little(out, rate * 4);
    little(out, 4, 2);
    little(out, 16, 2);
    out.write("data", 4);
    little(out, bytes);
  }
  for (int t = 0; t < blocks; ++t) {
    if (perform) {
      // A changing keyboard part over the clocked player, followed by spill.
      const int chord[] = {60, 55, 57, 53, 60, 55};
      if (t < 6 * 375 && t % 375 == 0)
        s.command(Key, chord[t / 375], 90);
      if (t < 6 * 375 && t % 375 == 300)
        s.command(Key, chord[t / 375], 0);
      if (t == 6 * 375)
        s.command(Play, 0);
    }
    s.render(128);
    if (raw)
      out.write(reinterpret_cast<char *>(s.stream), sizeof(s.stream));
    else
      for (int i = 0; i < 128; ++i)
        for (int ch = 0; ch < 2; ++ch)
          little(out, unsigned(int(std::clamp(s.stream[ch][i], -1.f, 1.f) * 32767)), 2);
  }
  return bool(out);
}
void log(Panel &s, unsigned start = 0) {
  if (s.historyCount - start > 512)
    start = s.historyCount - 512;
  for (unsigned i = start; i < s.historyCount; ++i) {
    auto &row = s.history[i % 512];
    auto ev = row.event;
    std::cout << row.time << ' ' << int(row.port) << ' ' << int(ev.status) << ' ' << int(ev.a)
              << ' ' << int(ev.b) << ' ' << ((ev.cable << 8) | ev.origin) << '\n';
  }
}
void ports(Panel &s) {
  for (Id p = 0; p < Jacks; ++p) {
    auto &info = s.engine.portInfo(p);
    std::cout << std::setw(2) << int(p) << (info.kind == Kind::midi ? " midi  " : " audio ")
              << (info.side == Side::source ? "out " : "in  ") << name(p) << '\n';
  }
}
void list(Panel &s) {
  auto &w = s.engine.requested();
  const char *state[] = {"off", "active", "+1 tick", "pending"};
  for (unsigned i = 0; i < w.count; ++i) {
    auto c = w.cables[i];
    std::cout << int(c.from) << ' ' << name(c.from) << (c.original ? " dry" : "") << " -> "
              << int(c.to) << ' ' << name(c.to) << "  " << state[int(s.engine.state(c, true))]
              << '\n';
  }
}
void help() {
  std::cout << "ports | list | clear | link FROM TO [dry] | cut FROM TO [dry] | online PORT 0/1\n"
               "note KEY VELOCITY | cc CC VALUE | play | stop | probe | tick COUNT | panic | "
               "resume | wav FILE SECONDS | quit\n";
}
void shell(Panel &s) {
  help();
  for (std::string line; std::getline(std::cin, line);) {
    std::istringstream in(line);
    std::string cmd;
    in >> cmd;
    int a = 0, b = 0;
    Error result = Error::ok;
    if (cmd == "quit")
      break;
    if (cmd == "ports")
      ports(s);
    else if (cmd == "list")
      list(s);
    else if (cmd == "wav") {
      std::string file;
      if (!(in >> file >> a) || a < 1 || a > 600 || !render(s, file, a * 375))
        std::cerr << "Expected wav FILE SECONDS (1..600)\n";
    } else if (cmd == "tick") {
      if (!(in >> a))
        a = 1;
      unsigned start = s.historyCount;
      for (int i = 0; i < std::clamp(a, 0, 600000); ++i)
        s.tick();
      log(s, start);
    } else if (cmd == "clear") {
      s.engine.edit().count = 0;
      result = s.engine.submit();
    } else if (cmd == "play" || cmd == "stop")
      result = s.command(Play, cmd == "play");
    else if (cmd == "panic")
      result = s.command(Panic);
    else if (cmd == "resume")
      result = s.command(Resume);
    else if (cmd == "probe")
      result = s.command(Probe);
    else if (in >> a >> b) {
      if (cmd == "note" || cmd == "cc")
        result = s.command(cmd == "note" ? Key : Colour, a, b);
      else if (unsigned(a) >= Jacks || unsigned(b) >= Jacks)
        result = Error::port;
      else if (cmd == "online") {
        result = s.engine.edit().online(a, b);
        if (result == Error::ok)
          result = s.engine.submit();
      } else if (cmd == "link" || cmd == "cut") {
        std::string dry;
        in >> dry;
        result = s.engine.edit().set({Id(a), Id(b), dry == "dry"}, cmd == "link");
        if (result == Error::ok)
          result = s.engine.submit();
      } else
        help();
    } else
      help();
    if (result != Error::ok)
      std::cerr << message(result) << '\n';
  }
}
} // namespace
int main(int argc, char **argv) {
  auto mainRig = std::make_unique<Panel>();
  auto &s = *mainRig;
  std::string cmd = argc > 1 ? argv[1] : "help";
  if (cmd == "ports")
    ports(s);
  else if (cmd == "shell")
    shell(s);
  else if (cmd == "probe") {
    s.edit();
    for (Id p : {Keys, Pattern, Knob, Peer})
      s.wiring->set({p, Record}, true);
    s.apply();
    s.command(Probe);
    s.render(128);
    log(s);
  } else if ((cmd == "render" || cmd == "reference") && argc >= 3) {
    s.command(Play, 1);
    if (cmd == "reference")
      s.command(Key, 60, 101);
    if (!render(s, argv[2], cmd == "reference" ? 375 : 3000, cmd == "reference", cmd == "render"))
      return 1;
    log(s);
  } else {
    std::cout << "patch-pc  ports | shell | probe | render OUT.wav | reference OUT.f32\n";
    return argc > 1 ? 1 : 0;
  }
}
