// R157 APC Steps and Detail against the real clock, using the same pad
// gestures as R157's own tests. No independent animation timeline.
#include "follow.hpp"
#include "apc/r157/apc.hpp"
#include <cassert>
#include <cstdio>

int main() {
  static apc::Performance ui;
  static mini::Sequencer song;
  for (int i = 0; i < 8; i++)
    assert(song.pattern({i, 0}, {mini::bar * 2}));
  apc::Event last{};
  auto send = [](void *ctx, const apc::Event &e) { *static_cast<apc::Event *>(ctx) = e; };
  apc::Surface a(ui, 48000, send, &last), b(ui, 48000, send, &last);
  auto frame = []() { return song.transport().frame; };
  auto input = [&](apc::Surface &s, int k, int velocity, int cable = 1) {
    assert(mm160::publishHeads(song, ui));
    assert(s.input(frame(), cable, velocity ? 144 : 128, k, velocity));
  };
  auto tap = [&](apc::Surface &s, int k) {
    input(s, k, 127);
    input(s, k, 0);
  };
  tap(a, 98);
  tap(a, live::coord(live::Steps));
  tap(b, 98);
  tap(b, live::coord(live::Detail));
  tap(a, 6);
  assert(a.panel.visibleBeat() == 6 && a.panel.t == 2);
  auto paint = [&](unsigned step) {
    assert(mm160::publishHeads(song, ui));
    auto p = mm160::position(song, 2);
    assert(p.step == step && p.playing && a.panel.page == live::Steps && a.panel.t == 2);
    assert(unsigned(a.panel.visibleBeat()) == p.beat && p.window(4, 24) == 4 * p.beat);
    apc::Feedback x{}, y{};
    assert(a.feedback(frame(), x) && b.feedback(frame(), y));
    assert(x.lamps[32 + p.beat][3] == 3 && y.lamps[8 + step][3] == 3);
    assert(x.lamps[8 * (step % 4) + 2][3] == 3);
    assert(b.panel.page == live::Detail && b.panel.stepTarget(8).index == 0);
    printf("frame=%llu step=%u beat=%u row=%u detail=%u\n", (unsigned long long)p.frame, step + 1,
           p.beat + 1, step % 4 + 1, step + 1);
  };
  song.play();
  song.advance(23999);
  paint(3);
  input(a, 10, 127);
  song.advance(1);
  paint(4);
  assert(a.panel.stepTarget(26).index == 7 && a.panel.editTarget(26).index == 3);
  input(a, 71, 117, 0);
  input(a, 10, 0);
  input(a, 71, 0, 0);
  auto &clip = ui.song.clip[2][0];
  assert(clip.steps[3].key == 71 && !clip.steps[7].vel);
  song.advance(23999);
  paint(7);
  input(b, live::coord(15), 127);
  song.advance(1);
  paint(8);
  assert(b.panel.editTarget(15).index == 7);
  input(b, live::coord(15), 0);
  assert(clip.steps[7].vel == 96 && !clip.steps[8].vel);
  song.advance(143999);
  paint(31);
  input(a, 10, 127);
  song.advance(1);
  paint(0);
  input(a, 10, 0);
  assert(clip.steps[31].vel == 96);
  assert(song.seek(mini::step * 23));
  paint(23);
  input(a, 34, 127);
  assert(song.seek(mini::step * 2));
  paint(2);
  input(a, 55, 88, 0);
  input(a, 55, 0, 0);
  input(a, 34, 0);
  assert(clip.steps[20].key == 55 && !clip.steps[0].vel);
  assert(last.status == 128 && last.path == apc::Path::Focus);
  song.stop();
  tap(a, 5);
  assert(mm160::publishHeads(song, ui) && a.panel.visibleBeat() == 5);
  assert(song.request({mini::Op::Launch, {7, 6}}));
  assert(!mm160::publishHeads(song, ui) && ui.song.slot[7] == 0);
  puts("R157 held edits, pairing, page follow, manual bank, refusal OK");
}
