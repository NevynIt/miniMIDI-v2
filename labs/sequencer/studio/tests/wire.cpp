// Test-only serial bridge. No USB, flash, audio or routing implementation here.
#include "editor.hpp"
#include "project.hpp"
#include "train.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

namespace {
mini::Sequencer seq;
studio::Train train;
unsigned preset = 0;
uint8_t project[studio::score_io::maxBytes];
unsigned length, offset;
bool append(const void *src, unsigned n) {
  if (length + n > sizeof project) return false;
  std::memcpy(project + length, src, n);
  length += n;
  return true;
}
bool pull(void *dst, unsigned n) {
  if (offset + n > length) return false;
  std::memcpy(dst, project + offset, n);
  offset += n;
  return true;
}
bool invoke(const char *line) {
  unsigned a, b, c;
  if (!std::strcmp(line, "show 2")) {
    train.start(seq);
    preset = 2;
  } else if (!std::strcmp(line, "lead")) {
    train.lead(seq);
  } else if (!std::strcmp(line, "start")) {
    seq.play();
  } else if (std::sscanf(line, "tick %u", &a) == 1) {
    train.tick(seq, a);
  } else if (std::sscanf(line, "key %u %u %u", &a, &b, &c) == 3) {
    return bool(seq.input(mini::Input::Record, mini::Midi::note(b, c, 0, a)));
  } else if (std::sscanf(line, "take %u", &a) == 1) {
    train.lead(seq);
    if (a) return bool(seq.overdub(a - 1));
    seq.endTake();
  } else if (std::sscanf(line, "undo %u", &a) == 1) {
    return bool(seq.undo({int(a) - 1, seq.head(a - 1).slot}));
  } else if (std::sscanf(line, "scene %u", &a) == 1) {
    train.lead(seq);
    return bool(seq.request({mini::Op::Scene, {0, int(a)}, mini::When::NextBar}));
  } else if (!std::strcmp(line, "save")) {
    length = 0;
    return studio::saveScore(seq, append);
  } else if (!std::strcmp(line, "recall")) {
    train.lead(seq);
    offset = 0;
    return studio::loadScore(seq, pull);
  } else
    return false;
  return true;
}
} // namespace
int main() {
  mini::demo::load(seq, 1);
  char line[768], reply[1024];
  while (std::fgets(line, sizeof line, stdin)) {
    line[std::strcspn(line, "\r\n")] = 0;
    if (!std::strcmp(line, "score stop")) train.lead(seq);
    if (!std::strcmp(line, "status")) {
      auto t = seq.transport();
      std::printf("{\"seq\":[1,%d,%d,%u,%d,%d,0,%d,0,0,0,%u,%u,0,1],"
                  "\"show\":[%u,%d,%u,%u,%d]}\n",
                  int(t.playing), t.milliBpm / 1000, unsigned(t.position / mini::step), t.recorder + 1,
                  seq.rows(), seq.head(0).slot, seq.stats().emitted, seq.stats().overflow, preset,
                  int(train.automatic()), train.section(), unsigned(t.position / mini::step) % 16,
                  int(t.playing));
    } else if (score::handle(seq, line, reply, sizeof reply))
      std::puts(reply);
    else
      std::puts(invoke(line) ? "OK" : "ERR");
    std::fflush(stdout);
  }
}
