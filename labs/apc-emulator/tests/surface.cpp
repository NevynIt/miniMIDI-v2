// Native, offline checks against the same implementation as the WASM session.
#include "../surfaces/session.cpp"
#include <cmath>
#include <cstdio>

int main() {
  init();
  assert(connection(0, 1) == 1 && connection(0, 5) == 1);
  assert(!route(10, 0, 1) && !route(0, 8, 1));
  assert(!keys(0x91, 60, 127) && !keys(0x90, 128, 127));
  assert(!render(0) && !render(33));
  assert(route(0, 7, 1) && connection(0, 7) == 4);
  render(1);
  assert(connection(0, 7) == 3);
  assert(online(1));
  render(1);
  assert(connection(0, 7) == 1);
  assert(route(9, 6, 1));
  render(1);
  assert(connection(9, 6) == 2);
  assert(route(9, 6, 0));
  render(1);
  assert(connection(9, 6) == 0);

  // The key reaches three destinations through one patch, hard left only.
  assert(changeStrip(1, 100, 0, 0, 3));
  assert(keys(0x90, 60, 105));
  render(8);
  assert(delivered[1] == 1 && delivered[5] == 1 && delivered[7] == 1);
  assert(peaks[7] > 1700 && peaks[8] == 0);
  assert(changeStrip(1, 100, 127, 0, 3));
  render(8);
  assert(peaks[7] == 0 && peaks[8] > 1700);
  assert(changeStrip(1, 100, 64, 1, 3));
  render(1);
  assert(!peaks[7] && !peaks[8]);
  assert(!changeStrip(6, 55, 64, 0, 7));
  assert(!changeStrip(5, 55, 64, 0, 7));
  assert(changeStrip(1, 100, 64, 0, 4));
  render(8);
  assert(!peaks[7] && !peaks[8]); // no dry path
  for (int i = 0; i < 4; ++i)
    render(32);
  assert(peaks[5] && peaks[7] && peaks[8]); // echo returned after 160 ms
  assert(keys(0x80, 60, 0));
  render(1);
  assert(transport(4, 0));
  render(32);
  assert(patch.muted() && !peaks[7] && !peaks[8]);
  assert(!transport(1, 0) && !keys(0x90, 60, 120));
  assert(transport(5, 0));
  assert(!patch.muted() && !seq.transport().playing);
  assert(changeStrip(1, 88, 47, 0, 7));

  // Stale gate and slot guards. Peel only the leading note of a chord.
  inspect();
  assert(steps[2][0].count == 3);
  auto id = steps[2][0].id;
  assert(writeStep(2, 0, 0, id, -1, 0, 0, 0));
  assert(!writeStep(2, 0, 0, id, -1, 0, 0, 0));
  assert(steps[2][0].count == 2);
  assert(!writeStep(2, 1, 0, 0, 60, 100, 90, 100));
  assert(writeStep(7, 0, 2, 0, 64, 100, 90, 100));
  inspect();
  id = steps[7][2].id;
  assert(id && writeStep(7, 0, 2, id, 63, 67, 45, 50));
  inspect();
  assert(steps[7][2].pitch == 63 && steps[7][2].velocity == 67 && steps[7][2].chance == 50);
  assert(!transport(3, 7));
  assert(transport(2, 7));
  assert(keys(0x90, 72, 81));
  render(32);
  assert(keys(0x80, 72, 0));
  render(4);
  assert(transport(2, 7));
  inspect();
  assert(takes[7][0] == 1 && slotsUsed[7][0] == 2);
  assert(transport(3, 7));
  inspect();
  assert(!takes[7][0] && slotsUsed[7][0] == 1);
  assert(launch(-1, 1));
  assert(seq.head(0).pending == 1 && seq.head(0).slot == 0);
  for (int i = 0; i < 52; ++i)
    render(32);
  for (int t = 0; t < 8; ++t)
    assert(seq.head(t).slot == 1 && seq.head(t).pending == none);
  assert(transport(0, 0) && !seq.transport().playing);
  assert(launch(0, 4) && seq.head(0).slot == 4 && seq.head(1).slot == 1);
  assert(tempo(180) && !tempo(400));
  assert(route(0, 5, 0));
  render(1);
  assert(!transport(2, 7) && !seq.transport().playing);
  snapshot();
  assert(!dropped && !patch.stats().dropped && !seq.stats().overflow);
  std::printf(
      "Native session OK. %zu-byte sequencer, %zu-byte patch engine, %zu-byte delay pair (host ABI).\n",
      sizeof(seq), sizeof(patch), sizeof(space));
}
