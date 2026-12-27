#include "support.hpp"
#include <cassert>
#include <cstdio>
using namespace rehearsal;

void local() {
  Level level;
  assert(level.set(25));
  hal::Controls<1> panel;
  assert(panel.append(hal::Kind::axis, 3, 32768, 8) == hal::Status::ok);
  int values[32]{};
  for (unsigned f = 0; f < 32; ++f) {
    if (f == panel[0].offset) {
      assert(knob(level, panel[0]) && level.get() == 50);
      assert(level.set(70)); // automation is the later writer at this frame
      assert(!level.set(101));
    }
    values[f] = level.get();
  }
  assert(values[7] == 25 && values[8] == 70 && values[31] == 70);
}

void headless() {
  Endpoint<hal::Controls<1>> pedal(3);
  auto s = pedal.attach();
  Peer foot(pedal);
  Endpoint<ByteStream> remote(4);
  auto other = remote.attach();
  Peer panel(remote);
  Editor editor({1, 32});
  const Span old = editor.read();
  assert(editor.submit(foot, s, 1, 0, {9, 4}) == Result::queued);
  Span recall{};
  {
    auto &controls = pedal.access(s)->rx;
    assert(controls.append(hal::Kind::button, 7, 1) == hal::Status::ok);
    const auto &c = controls[0];
    if (c.kind == hal::Kind::button && c.id == 7 && c.x)
      recall = {9, 12};
    controls.clear();
    assert(controls.append(hal::Kind::button, 7, 0) == hal::Status::ok);
    controls.clear();
  }
  assert(editor.submit(foot, s, 2, 0, recall) == Result::busy);
  assert(editor.step<selectSpan>().result == Result::refused &&
         editor.read() == old);
  assert(editor.submit(foot, s, 2, 0, recall) == Result::queued);
  assert(advance(editor.read(), 4) == 5);
  auto cut = editor.step<selectSpan>();
  assert(cut.result == Result::applied && cut.sequence == 2 &&
         cut.revision == 1);
  assert(advance(editor.read(), 4) == 9 && advance(editor.read(), 12) == 9);
  assert(advance(old, 12) == 13);
  assert(editor.submit(panel, other, 1, 0, {1, 8}) == Result::queued);
  assert(editor.step<selectSpan>().result == Result::stale &&
         editor.read() == recall);
  assert(remote.detach(other) && pedal.detach(s));
}

void surfaces() {
  Endpoint<MidiWindow> apc(1);
  Endpoint<ByteStream> browser(2);
  auto a = apc.attach(), b = browser.attach();
  Peer pad(apc), web(browser);
  Board board({0});
  Lamps lamps{};
  Held<Byte> key;
  Music music;
  assert(music.press(key, 60, board.read()));
  assert(music.out[0].port == 0);
  music.out.clear(); // delivered
  {
    // Fixture mapping on a dedicated APC control cable.
    auto &rx = apc.access(a)->rx;
    assert(rx.append(0, {0x90, 41, 127}) == Delivery::ok);
    assert(rx.append(0, {0x80, 41, 0}, 1) == Delivery::ok);
    for (unsigned i = 0; i < rx.size(); ++i) {
      auto m = rx[i].message;
      if (m.status == 0x90 && m.b && m.a == 41)
        assert(board.submit(pad, a, 1, 0, 1) == Result::queued);
    }
    rx.clear();
  }
  assert(board.submit(web, b, 1, 0, 0) == Result::queued);
  assert(board.submit(web, b, 2, 0, 1) == Result::busy);
  assert(paint(board, lamps) && lamps.bytes[1] == 255 && !lamps.bytes[4]);
  const auto cut = board.step<route>();
  assert(cut.result == Result::applied && cut.source.id == a.id);
  assert(board.step<route>().result == Result::stale);
  assert(paint(board, lamps) && lamps.bytes[4] == 255 && !lamps.bytes[1]);
  assert(!music.out.size() && !key.capture(65));
  assert(board.submit(pad, a, 2, 1, 0) == Result::queued);
  // Quiesce ingress. Keep the distinguishable action across delivery failure.
  assert(!music.release(key, board.read(), false) && *key.get() == 60);
  assert(music.release(key, board.read(), true) && !key.get());
  assert(music.out[0].port == 1 && music.out[0].message.a == 60 &&
         music.out[0].message.release());
  music.out.clear();
  assert(apc.detach(a));
  auto fresh = apc.attach();
  assert(board.step<route>().result == Result::offline &&
         board.revision() == 1);
  assert(board.submit(pad, a, 3, 1, 0) == Result::offline);
  assert(board.submit(pad, fresh, 1, 1, 0) == Result::queued);
  assert(board.submit(pad, fresh, 1, 1, 0) == Result::duplicate);
  assert(board.submit(web, b, 2, 1, 1) == Result::queued);
  assert(music.returns.append(0, {0x90, 72, 100}) == Delivery::ok);
  music.panic();
  assert(!music.returns.size() && music.externalSilence && !music.resume());
  assert(board.step<route>().result == Result::applied);
  assert(board.step<route>().result == Result::stale);
  assert(!music.press(key, 64, board.read()));
  music.externalSilence = false; // adapter acknowledges
  assert(music.resume() && music.press(key, 64, board.read()));
  assert(music.release(key, board.read(), true));
  music.out.clear();
  assert(apc.detach(fresh) && browser.detach(b));
}

int main() {
  static_assert(!fits<Editor>(256, 2, 2, 900, 450));
  static_assert(fits<Board>(256, 2, 2, 600, 300));
  static_assert(fits<Editor>(256, 1, 1, 600, 450));
  static_assert(!fits<Board>(256, 2, 1, 600, 300));
  static_assert(!fits<Editor>(256, 1, 1, 449, 450));
  Lamps boot{};
  Startup<Lamps> bios(boot);
  assert(bios.get()->put(0, 0, 255, 0, 0));
  assert(bios.take() == &boot && !bios.get() && !bios.take());
  local();
  headless();
  surfaces();
  assert(!bios.get());
  std::printf(
      "ok level=%zu held=%zu board=%zu editor=%zu peer=%zu pixels=%zu\n",
      sizeof(Level), sizeof(Held<Byte>), sizeof(Board), sizeof(Editor),
      sizeof(Peer), sizeof(Lamps));
}
