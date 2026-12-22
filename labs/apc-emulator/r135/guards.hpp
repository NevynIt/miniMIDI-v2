#pragma once
#include "browser.hpp"
#include "fixtures.hpp"
#include <cassert>
#include <memory>

namespace r135::test {
struct Invalid {
  unsigned test = 0;
  Page *page = nullptr;
  Query query{};
  void begin(Query q, Page &p, Program *, u32) {
    page = &p;
    query = q;
  }
  Notice poll(u32) {
    auto &row = page->items[0];
    row.id = {1, 0, 0, 0, Kind::DS};
    page->total = page->count = 1;
    if (test == 0)
      page->count = pageSize + 1;
    if (test == 1)
      std::memset(row.name, 'X', sizeof row.name);
    if (test == 2)
      page->first = ~0u;
    if (test == 3)
      row.id.kind = Kind::Preset;
    if (test == 4)
      page->count = 0;
    return {query.generation, State::Done, 100, 0};
  }
  void cancel() { page = nullptr; }
};

inline void guardTests() {
  auto s = std::make_unique<Sound>();
  Invalid bad;
  Browser<Invalid> invalid(*s, bad);
  for (unsigned i = 0; i < 5; ++i) {
    bad.test = i;
    s->gesture(Key::Open);
    invalid.poll(0);
    assert(invalid.error == State::BadData && !invalid.focus() && !invalid.page.count);
    r113::View v;
    invalid.paint(v);
    assert(std::strstr(v.line[5], "BAD DATA"));
  }
  fixture::Reader reader;
  reader.init();
  reader.delay = 0;
  Browser<fixture::Reader> b(*s, reader);
  // Rollover while opening, then load entirely between two audio blocks.
  s->gesture(Key::Open);
  b.poll(~100u);
  b.poll(1500);
  assert(b.page.count == 4 && b.reading);
  s->gesture(Key::Pick, 1);
  s->gesture(Key::Enter);
  for (unsigned i = 0; i < 40; i++)
    b.poll(7000 + i);
  assert(b.state == PhaseUI::Switching && b.staging >= 0);
  s->gesture(Key::Cancel);
  s->latch(false);
  b.poll(8000);
  assert(!s->current && !b.current() && b.state == PhaseUI::Cancelled && s->rejected == 1);
  s->gesture(Key::Enter);
  b.poll(9000);
  // Even an otherwise successful load must match both identity and bounds.
  auto &program = s->slots[b.staging].program;
  assert(program.valid(b.wanted.id));
  ++program.id.source;
  for (unsigned i = 0; i < 40; i++)
    b.poll(9100 + i);
  s->latch(false);
  assert(!s->current && b.error == State::BadData);
  --program.id.source;
  program.zone[0].frames = 65535;
  assert(!program.valid(program.id));
  s->gesture(Key::Enter);
  for (unsigned i = 0; i < 40; i++)
    b.poll(9200 + i);
  s->latch(false);
  b.poll(9300);
  assert(s->current && b.current()->id.source == fixture::Halo);
  assert(b.reading);
  b.poll(10300);
  b.poll(14300);
  assert(!b.reading && b.page.count == 6 && b.focus()->id.source == fixture::Halo);
  // Pedal-up releases an earlier C, not a held retrigger or a second source.
  s->attack(0, 60, 98);
  s->off(0, 60, true);
  s->attack(0, 60, 90);
  s->attack(1, 60, 88);
  assert(s->count() == 3);
  s->off(0, -1, false);
  assert(s->voices[0].release && !s->voices[1].release && !s->voices[2].release);
  s->detach(1);
  assert(s->mask == 3);
  for (unsigned i = 0; i < 6; ++i)
    s->attack(0, 62, 90);
  s->attack(0, 64, 90);
  assert(s->refused == 1 && s->mask == 255 && s->voices[1].key == 60);
  // Full control queue cannot prevent release, panic or a return to factory.
  for (unsigned i = 0; i < Mail::size; ++i)
    s->gesture(Key::Move, 1);
  s->gesture(Key::Builtin);
  s->silence();
  s->latch(true);
  b.poll(14400);
  assert(b.error == State::Full && !s->current && !s->count() && s->mail.overflow == 1);
  std::puts("Rejected bad pages, mismatched and oversize audio, cancelled ready offer. Timer "
            "wrap, pedal retrigger, detach and saturation OK");
}
} // namespace r135::test
