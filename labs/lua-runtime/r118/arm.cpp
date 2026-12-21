// Adapted from r93/arm. Count instructions between marked points, no peripherals.
#include "fixture.hpp"
#include "mailbox.hpp"
#include "vectors.hpp"
#include <new>
using namespace demo;
extern "C" {
unsigned results[14];
void *__dso_handle = nullptr;
void _init() {}
void _fini() {}
}
alignas(Band) static unsigned char store[sizeof(Band)];
extern "C" __attribute__((noinline)) void point(unsigned tag) {
  asm volatile("" : : "r"(tag) : "memory");
}
extern "C" void exercise() {
  auto &b = *new (store) Band;
  Mailbox box;
  Reply reply;
  box.session(701);
  results[1] = sizeof(Console);
  results[2] = sizeof(Mailbox);
  results[3] = sizeof(Line);
  results[4] = sizeof(Reply);
  results[5] = sizeof(r117::Rack);
  results[6] = sizeof(Command);
  results[7] = b.music.seq.rows();
  Command read{};
  read.op = 'Q';
  read.n = 6;
  put(read.data, 701);
  read.data[4] = 2;
  point(0);
  box.step(b.console, 0);
  point(1);
  box.post(read);
  point(2);
  box.step(b.console, 1);
  point(3);
  results[8] = box.take(reply, 156);
  point(4);
  Upload edit;
  if (edit.stage(b.console) != Code::ready) return;
  point(5);
  box.step(b.console, 16);
  point(6);
  results[9] = b.music.song.clip[2][0].steps[24].key;
  Upload dense(2, 2, 32, 701, 32);
  if (dense.stage(b.console) != Code::ready) return;
  point(7);
  box.step(b.console, 32);
  point(8);
  results[10] = b.music.seq.rows();
  results[11] = b.console.revision();
  results[12] = b.music.drops;
  results[0] = 1;
}
