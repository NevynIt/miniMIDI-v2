#include "rig.hpp"
#include <emscripten.h>
namespace {
r135::Rig rig;
int16_t stream[4096];
unsigned readAt = 96;
} // namespace
#define API extern "C" EMSCRIPTEN_KEEPALIVE
API const uint8_t *keyLights(int cable) {
  static uint8_t lights[73];
  rig.panel.keyLights(lights, cable);
  return lights;
}
API void init() { rig.init(); }
API unsigned input(unsigned cable, unsigned s, unsigned n, unsigned v) {
  auto ok = rig.midi(cable, s, n, v);
  if (rig.music.panic || (cable == 1 && n == 81))
    readAt = 96;
  return ok;
}
API void fault(unsigned type, unsigned value) {
  rig.fault(type, value);
  if (type == 7)
    readAt = 96;
}
API uint32_t lamp(unsigned i) { return rig.lamp(i); }
API const uint8_t *oled() { return rig.oled.bus.ram.data(); }
API const char *line(unsigned i) { return i < 8 ? rig.displayed.line[i] : ""; }
API const char *name(int i) {
  auto &b = rig.browser;
  if (i == -1)
    return b.current() ? b.current()->name : "Built-in Reed";
  if (i == -2)
    return b.status();
  if (i == -3)
    return b.path[b.depth].name;
  if (i == -4)
    return b.focus() ? b.focus()->name : "";
  if (i == -5)
    return r135::fixture::path[b.loc().folder];
  if (i == -6)
    return r135::fixture::path[rig.source()];
  if (i == -7)
    return rig.panel.msg;
  if (i == -8)
    return live::names[std::max(0, rig.panel.keyTarget())];
  return unsigned(i) < b.page.count ? b.page.items[i].name : "";
}
API unsigned state(unsigned i) {
  auto &b = rig.browser;
  auto &m = rig.music;
  auto *it = b.current();
  auto *focus = b.focus();
  switch (i) {
  case 0:
    return rig.panel.page;
  case 1:
    return m.seq.transport().playing;
  case 2:
    return m.panic;
  case 3:
    return m.song.master;
  case 4:
    return rig.source();
  case 5:
    return b.page.count;
  case 6:
    return b.loc().row;
  case 7:
    return b.page.first;
  case 8:
    return b.page.total;
  case 9:
    return b.progress;
  case 10:
    return unsigned(b.state);
  case 11:
    return b.shown;
  case 12:
    return rig.sound.count();
  case 13:
    return rig.reader.bytes;
  case 14:
    return rig.oled.bus.lit && !rig.oled.screen.retrying() &&
           rig.oled.bus.fault == model::Wire::None;
  case 15:
    return rig.oled.screen.faults;
  case 16:
    return it ? it->id.bank : 0;
  case 17:
    return it ? it->id.program : 0;
  case 18:
    return m.frames;
  case 19:
    return rig.sound.strikes;
  case 20:
    return rig.sound.unassigned;
  case 21:
    return b.stale;
  case 22:
    return m.drops;
  case 23:
    return rig.layers();
  case 24:
    return rig.music.pedal[0];
  case 25:
    return b.path[b.depth].presets;
  case 26:
    return rig.player.showing;
  case 27:
    return rig.music.recording;
  case 28:
    return unsigned(m.seq.transport().position / mini::step % 32);
  case 29:
    return focus ? unsigned(focus->id.kind) : 0;
  case 30:
    return focus ? focus->id.bank : 0;
  case 31:
    return focus ? focus->id.program : 0;
  case 32:
    return b.busy();
  case 33:
    return rig.oled.screen.frames;
  case 34:
    return rig.sound.refused;
  case 35:
    return rig.player.completed;
  case 36:
    return rig.sound.current && rig.sound.slots[rig.sound.current - 1].program.shortened;
  case 37:
    return m.song.tempo;
  case 38:
    return rig.sound.current ? rig.sound.slots[rig.sound.current - 1].program.count : 0;
  case 39:
    return rig.reader.failNext;
  case 40:
    return rig.panel.keyTarget() < 0 ? 2 : unsigned(rig.panel.keyTarget());
  default:
    return 0;
  }
}
API unsigned item(unsigned row, unsigned field) {
  auto &p = rig.browser.page;
  if (row >= p.count)
    return 0;
  auto &id = p.items[row].id;
  auto *current = rig.browser.current();
  return field == 0   ? unsigned(id.kind)
         : field == 1 ? id.bank
         : field == 2 ? id.program
                      : current && current->id == id;
}
// Replay uses exact 48-frame blocks. Browser audio requests 64-frame chunks.
API int16_t *render(unsigned frames) {
  if (frames > 2048)
    return nullptr;
  for (unsigned i = 0; i < frames * 2; ++i) {
    if (readAt == 96) {
      rig.render();
      readAt = 0;
    }
    stream[i] = rig.block[readAt++];
  }
  return stream;
}
