#include "picker.hpp"
#include "../r66/oled.hpp"
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define MAP_API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define MAP_API extern "C"
#endif

namespace {
using namespace apc::map;
Picker picker;
} // namespace
MAP_API unsigned choose(int input, int value, uint32_t ms) {
  if (unsigned(input) > unsigned(Input::Reset))
    return 0;
  return picker.input(Input(input), value, ms);
}
MAP_API int mapValue(int field) {
  switch (field) {
  case 0:
    return picker.page;
  case 1:
    return picker.previous;
  case 2:
    return picker.selecting;
  case 3:
    return picker.candidate;
  case 4:
    return picker.cross;
  case 5:
    return picker.modified();
  case 6:
    return picker.shift;
  case 7:
    return int(picker.pedal);
  case 8:
    return picker.count();
  case 9:
    return graceMs;
  default:
    return -1;
  }
}
MAP_API int mapHit(int cell) {
  if (cell < 8 || cell >= 40)
    return -1;
  const auto h = strike(unsigned(cell));
  return int(h.voice * 128 + h.velocity);
}
MAP_API int mapGlyph(int ch, int column) {
  return unsigned(column) < 5 && unsigned(ch) < 128 ? apc::files::Screen::glyph(char(ch), column)
                                                    : 0;
}
