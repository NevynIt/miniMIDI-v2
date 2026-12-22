#include "hardware/clocks.h"
#include "hardware/watchdog.h"
#include "peer.hpp"
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "rp.hpp"
#include "snapshot.hpp"
#include "tusb.h"
#include <cstdio>
using namespace r163;
static unsigned note;
static constexpr auto driveImage = guide();
static unsigned phase, events;
static bool play(void *, Byte, const Event &e) {
  ++events;
  auto op = e.status & 240;
  if (op == 144 && e.b)
    ++note;
  else if ((op == 128 || op == 144) && note)
    --note;
  else if (op == 176 && (e.a == 120 || e.a == 123))
    note = 0;
  return true;
}
static bool panel(void *, Key, const Event &) {
  ++events;
  return true;
}
static Graph graph({nullptr, play, panel, nullptr,
                    [](void *, Frame) { note = false; }});
static Ports io(graph);
#if R163_BOARD == 0 && !defined(R163_NO_LINK)
static Peer peer{graph, io.plan};
#endif
static Graph::Audio audio;
static bool render(void *, Frame, unsigned n, int16_t *d) {
  for (unsigned k = 0; k < n; k++) {
    int16_t y = note ? (phase++ % 96 < 48 ? 32 : -32) : 0;
    d[2 * k] = d[2 * k + 1] = y;
  }
  return true;
}
static Project patch;
static void handle(char *s) {
  char out[256] = "unknown";
  unsigned a, b, c;
  auto &d = io.devices;
  Code code = Code::Invalid;
  if (!strcmp(s, "bootsel") || !strcmp(s, "BOOTSEL") || !strcmp(s, "reboot"))
    io.reboot(s[0] != 'r');
  if (!strcmp(s, "id") || !strcmp(s, "ping")) {
    char id[17];
    pico_get_unique_board_id_string(id, sizeof id);
    snprintf(out, sizeof out,
             "%s %s events=%u held=%u err=%lu host=%d nodes=%u",
             board[R163_BOARD].name, id, events, graph.held(), io.errors,
             io.host, d.hub.usage().nodes);
  } else if (!strcmp(s, "host"))
    code = io.enable(Host);
#if R163_BOARD == 0 && !defined(R163_NO_LINK)
  else if (!strcmp(s, "link base"))
    code = startLink(peer, true);
  else if (!strcmp(s, "link follower"))
    code = startLink(peer, false);
  else if (!strcmp(s, "link off")) {
    stopLink(peer, io.now);
    code = Code::Ok;
  }
#endif
  else if (!strcmp(s, "sd"))
    code = io.enable(Card);
  else if (!strcmp(s, "din"))
    code = io.enable(Din);
  else if (!strcmp(s, "panic")) {
    io.mute();
    code = graph.panic(io.now);
  } else if (!strcmp(s, "resume"))
    code = graph.resume(io.now);
  else if (!strcmp(s, "off")) {
    io.mute();
#if R163_BOARD == 0 && !defined(R163_NO_LINK)
    stopLink(peer, io.now);
#endif
    code = Code::Ok;
  } else if (!strcmp(s, "card off"))
    code = io.disable(Card);
  else if (!strcmp(s, "din off"))
    code = io.disable(Din);
  else if (!strcmp(s, "pc")) {
    io.sendPCM = io.outputAlt;
    code = io.sendPCM ? Code::Ok : Code::Absent;
  } else if (sscanf(s, "port %u %u", &a, &b) == 2 && a < inv::maxDevices) {
    auto &n = d.hub.nodes[a];
    if (n.epoch && b < n.count) {
      auto &o = n.options[b];
      snprintf(out, sizeof out,
               "path=%lu vid=%04x pid=%04x epoch=%lu options=%u kind=%u "
               "cable=%u itf=%u",
               n.path, n.vid, n.pid, n.epoch, n.count, unsigned(o.kind),
               o.cable, o.itf);
    }
  } else if (sscanf(s, "bind %u %u %u", &a, &b, &c) == 3 && c < inv::maxOptions)
    code = io.assign(d.save(a, {b, Byte(c)}));
  else if (sscanf(s, "forget %u", &a) == 1)
    code = io.forget(a);
  else if (sscanf(s, "read %u %u", &a, &b) == 2)
    code = io.prefetch(a, b);
  else if (sscanf(s, "state %u", &a) == 1) {
    auto view = graph.view(a);
    snprintf(out, sizeof out, "key=%u state=%s generation=%lu caps=%u", a,
             reason(view.state), view.ticket.generation, view.info.caps);
  } else if (sscanf(s, "route %u", &a) == 1) {
    patch = graph.patch();
    auto to = patch.find(a);
    if (to != none && patch.stereo(patch.find(1), to))
      code = graph.apply(patch);
  } else if (sscanf(s, "arm %u %u", &a, &b) == 2)
    code = io.arm(a, b);
  tud_cdc_write_str(code == Code::Invalid ? out : reason(code));
  tud_cdc_write_str("\r\n");
  tud_cdc_write_flush();
}
int main() {
  if (watchdog_enable_caused_reboot())
    reset_usb_boot(0, 0);
  set_sys_clock_khz(board[R163_BOARD].mhz * 1000, true);
  watchdog_enable(3500, true);
  Ticket src{};
  graph.attach({1, Capture, Path::Virtual}, {nullptr, nullptr, render}, src);
  patch = graph.patch();
  patch.stereo(0, patch.add(io.ids.toPC, Playback));
  graph.apply(patch);
  io.snapshot(driveImage.data(), driveImage.size() / 512);
  io.start();
  Frame at = 0;
  uint32_t due = time_us_32();
  char line[80];
  unsigned pos = 0;
  for (;;) {
    watchdog_update();
    io.poll(at);
#if R163_BOARD == 0 && !defined(R163_NO_LINK)
    pollLink(peer, at);
#endif
    if (tud_cdc_available()) {
      int ch = tud_cdc_read_char();
      if (ch == 10 || ch == 13) {
        if (pos && pos < sizeof line) {
          line[pos] = 0;
          handle(line);
        }
        pos = 0;
      } else if (ch >= 32 && ch < 127 && pos < sizeof line)
        line[pos++] = ch;
    }
    if (int32_t(time_us_32() - due) >= 0) {
      graph.render(at, 48, audio);
      at += 48;
      due += 1000;
      if (int32_t(time_us_32() - due) > 2000)
        due = time_us_32() + 1000;
    }
  }
}
