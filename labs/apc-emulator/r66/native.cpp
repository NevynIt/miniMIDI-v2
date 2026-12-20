// Feed the exact editor commands that ran in WASM to the native implementation.
// Binary output is just the small numeric fields followed by all 1024 OLED bytes.
#include "sim.cpp"
#include <cassert>
#include <initializer_list>
#include <cstdio>

int main() {
  using namespace apc::files;
  static_assert(sizeof(Screen::bytes) == 1024);
  static_assert(sizeof(Rehearsal) <= 2048);
  assert(shortcut(true, 71) && !shortcut(false, 71) && !shortcut(true, 70));
  assert(!fileChar(-1) && !fileChar(40));
  // External writer changed the directory after preview but before commit.
  Editor e;
  Directory d;
  e.toggle();
  for (unsigned note : {unsigned(saveAs), 32u, unsigned(ok)}) {
    e.down(note, d);
    e.up(note, false, d);
  }
  assert(e.mode == Mode::Save);
  e.down(64, d);
  ++d.generation;
  assert(e.up(64, false, d).action == Action::None);
  assert(e.mode == Mode::Edit && e.notice == Notice::Changed && !strcmp(e.draft.text, "A"));

  int op, arg, bpm, mainLevel;
  while (std::scanf("%d%d%d%d", &op, &arg, &bpm, &mainLevel) == 4) {
    if (op == -1) {
      rehearsal = Rehearsal{};
      continue;
    }
    fileEvent(op, arg, bpm, mainLevel);
    for (int i = 0; i < 13; ++i)
      std::putchar(fileField(i) & 255);
    std::fwrite(rehearsal.oled.bytes, 1, 1024, stdout);
  }
  return std::feof(stdin) ? 0 : 1;
}
