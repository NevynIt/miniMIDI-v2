// Run with the Ensemble pool sizes too. No Pico SDK, host MIDI, device access or mock grid.
#include "../ensemble/editor.hpp"
#include "grooves.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>

using namespace mini;
static Sequencer s;
static char reply[1024];
static const char *run(const char *line) {
  assert(score::handle(s, line, reply, sizeof reply));
  assert(!std::strchr(reply, '\n'));
  return reply;
}
static void ok(const char *line) {
  assert(!std::strcmp(run(line), "OK"));
}
static void err(const char *line) {
  assert(!std::strcmp(run(line), "ERR"));
}
static void checks() {
  demo::load(s);
  assert(!score::handle(s, "start", reply, sizeof reply));
  assert(!score::handle(s, "scoreboard", reply, sizeof reply));
  assert(s.rows() == 125);
  assert(std::strstr(run("score grid 5 0"), "2369,0]"));
  assert(std::strstr(run("score step 5 0 1"), "[20,38,115,275,100,1,1]"));
  ok("score flip 1 0 2");
  assert(s.rows() == 126);
  assert(std::strstr(run("score grid 5 0"), "2371,0]"));
  ok("score flip 1 0 2");
  ok("score hit 5 0 1 20 40 95 120 90 2 3");
  assert(std::strstr(run("score step 5 0 1"), "[20,40,95,120,90,2,3]"));
  ok("score feel 5 2 1 2 0");
  assert(s.mix(4).speed == 1 && s.mix(4).direction == Direction::Reverse);
  ok("score size 5 0 28");
  assert(s.pattern({4, 0}).length == 7 * beat);
  ok("score flip 5 0 28");
  assert(std::strstr(run("score grid 5 1"), "28,0,2048,0]"));
  for (auto line :
       {"score grid 0 0", "score grid 5 4", "score flip 2 0 0", "score flip 2 3 2", "score flip 1 0 17",
        "score flip 2 0 2 4", "score flip 4294967297 0 1", "score flip -1 0 1", "score size 5 0 0",
        "score size 5 0 65", "score flip 5 1 12", "score hit 5 0 1 0 40 95 90 100 2 1",
        "score hit 5 0 1 20 35 128 90 100 2 1", "score one garbage", "score pass 0 0", "score "})
    err(line);
  char buf[18];
  std::memset(buf, 42, sizeof buf);
  assert(score::handle(s, "score grid 1 0", buf, 16));
  assert(!std::strcmp(buf, "ERR") && buf[16] == 42);
  s.play();
  ok("score launch 5 1");
  assert(s.head(4).pending == 1);
  s.advance(2000);
  ok("score one");
  s.advance(1);
  assert(s.head(4).slot == 1);
  err("score flip 5 0 2");
  ok("score stop");
  assert(!s.transport().playing);
  ok("score chain 2");
  assert(s.head(1).count == 4);
  s.reset();
  s.play();
  assert(s.overdub(3));
  for (int i = 0; i < 16; i++) {
    s.input(Input::Record, Midi::note(45));
    s.advance(125);
    s.input(Input::Record, Midi::note(45, 0));
    s.advance(96000 - 125);
  }
  s.endTake();
  auto line = run("score grid 4 0");
  assert(std::strstr(line, "[2,1,0]") && std::strlen(line) < 1024);
  ok("score pass 2 1");
  assert(std::strstr(run("score grid 4 0"), "[2,1,1]"));
  ok("score flip 4 0 1");
  ok("score flip 4 0 1");
  assert(s.rows() == 32);
  assert(s.undo({3, 0}) && s.rows() == 0);
  for (int i = 0; i < maxRows; ++i)
    assert(s.add({4, 0}, {0, step, Midi::note(60)}));
  err("score flip 1 0 4");
  std::printf("Score editor OK, %d tracks, %d slots, %d rows, bounded replies\n", tracks, slots,
              maxRows);
}
int main(int argc, char **) {
  if (argc == 1) {
    checks();
    return 0;
  }
  demo::load(s);
  char line[768];
  while (std::fgets(line, sizeof line, stdin)) {
    line[std::strcspn(line, "\r\n")] = 0;
    unsigned a = 0, b = 0, c = 0;
    if (score::handle(s, line, reply, sizeof reply))
      puts(reply);
    else if (!std::strcmp(line, "start")) {
      s.play();
      puts("OK");
    } else if (std::sscanf(line, "tick %u", &a) == 1) {
      s.advance(a);
      puts("OK");
    } else if (std::sscanf(line, "song %u", &a) == 1) {
      demo::load(s, a);
      puts("OK");
    } else if (std::sscanf(line, "scene %u", &a) == 1)
      puts(s.request({Op::Scene, {0, int(a)}, When::NextBar}) ? "OK" : "ERR");
    else if (std::sscanf(line, "key %u %u %u", &a, &b, &c) == 3)
      puts(s.input(Input::Record, Midi::note(b, c, 15, a)) ? "OK" : "ERR");
    else if (std::sscanf(line, "take %u", &a) == 1) {
      if (a)
        puts(s.overdub(a - 1) ? "OK" : "ERR");
      else {
        s.endTake();
        puts("OK");
      }
    } else if (std::sscanf(line, "undo %u", &a) == 1)
      puts(s.undo({int(a - 1), s.head(a - 1).slot}) ? "OK" : "ERR");
    else
      puts("ERR");
    std::fflush(stdout);
  }
}
