#include "hat.hpp"
namespace lcd259 {
void Controller::message(const char *s) {
  unsigned i = 0;
  while (i < 18 && s[i]) {
    ui.state.message[i] = s[i];
    ++i;
  }
  ui.state.message[i] = 0;
}
void Controller::focus() {
  ui.cursor = ui.state.running ? ui.state.step : manual;
  ui.first = ui.view == Steps ? ui.cursor / 4 * 4 : 0;
}
void Controller::head(unsigned step) {
  ui.state.step = step % 32;
  focus();
}
bool Controller::sync(const action_state &s) {
  if (s.count != 3 || s.revision < revision || s.values[0] > 4)
    return false;
  revision = s.revision;
  ui.state.sound = s.values[0] & 1;
  ui.state.running = s.values[0] & 2;
  ui.state.panic = s.values[0] == 4;
  ui.state.hits = s.values[1];
  if (ui.state.panic)
    ui.held = false;
  focus();
  return true;
}
bool Controller::start(action_peer p, const action_state &s, uint16_t dev,
                       uint32_t generation) {
  if (p.client >= ACTION_CLIENTS || !dev || !generation || !p.ticket ||
      !p.epoch)
    return false;
  *this = Controller{};
  owner = p;
  device = dev;
  session = generation;
  ui.note = 60;
  return sync(s);
}
action_status Controller::send(action_hub &h, unsigned id, unsigned v,
                               unsigned expected) {
  if (pending) {
    message("WAIT FOR RESULT");
    return status = L03_BUSY;
  }
  if (sequence == UINT32_MAX) {
    message("RECONNECT");
    return status = L03_EXHAUSTED;
  }
  request = {owner, ++sequence, expected, id, v};
  status = action_submit(&h, request);
  if (status == L03_QUEUED) {
    pending = sequence;
    message("QUEUED");
  } else
    message(status == L03_BUSY ? "QUEUE FULL" : "NOT SUBMITTED");
  return status;
}
bool Controller::feedback(const action_result &r) {
  const auto &p = r.request.peer;
  if (!pending || p.ticket != owner.ticket || p.epoch != owner.epoch ||
      p.client != owner.client || r.request.sequence != pending ||
      r.request.expected != request.expected || r.request.id != request.id ||
      r.request.value != request.value || r.status < L03_APPLIED ||
      r.status >= L03_ERROR || (r.state.revision >= revision && !sync(r.state)))
    return false;
  pending = 0;
  status = r.status;
  message(status == L03_APPLIED     ? "APPLIED"
          : status == L03_UNCHANGED ? "UNCHANGED"
          : status == L03_STALE     ? "STALE  TRY AGAIN"
          : status == L03_REFUSED   ? "REFUSED"
                                    : "ACTION FAILED");
  return true;
}
action_status Controller::input(const hc_batch &b, action_hub &h) {
  if (!session || b.count > HC_MAX)
    return L03_ERROR;
  unsigned old = ui.pressed, mask = old;
  for (unsigned i = 0; i < b.count; i++) {
    const auto &e = b.events[i];
    if (e.device != device || e.session != session)
      return L03_OFFLINE;
    if (e.kind == HC_DEVICE && e.action == HC_LOST) {
      ui.held = false;
      ui.pressed = 0;
      session = 0;
      message("DISCONNECTED");
      return status = L03_OFFLINE;
    }
    if (e.kind != HC_BUTTON || e.id >= 8 ||
        (e.action != HC_UP && e.action != HC_DOWN))
      return L03_UNKNOWN;
    if (e.action == HC_DOWN)
      mask |= 1u << e.id;
    else
      mask &= ~(1u << e.id);
  }
  ui.pressed = mask;
  unsigned down = mask & ~old;
  if ((mask | old) & K3) {
    ui.held = false;
    return down & K3 ? send(h, Mode, 4, revision) : L03_IDLE;
  }
  if (down & (K1 | K2)) {
    ui.held = false;
    return send(h, Mode,
                (unsigned(ui.state.sound) + 2u * ui.state.running) ^
                    (down & K1 ? 1u : 2u),
                revision);
  }
  if (ui.held && !(mask & Center)) {
    ui.held = false;
    return send(h, Pattern, ui.state.hits ^ (1u << anchor), anchorRevision);
  }
  if (down && !pending)
    message("");
  ui.view = View((ui.view + 4 + !!(down & Down) - !!(down & Up)) % 4);
  int delta = !!(down & Right) - !!(down & Left);
  if (ui.view == Play) {
    int n = ui.note + delta;
    if (n >= 0 && n <= 127)
      ui.note = n;
  } else if (ui.view == Channel)
    ui.channel = (ui.channel + 16 + delta) % 16;
  else if (!ui.state.running)
    manual = (manual + 32 + delta) % 32;
  focus();
  if (down & Center) {
    if (ui.view == Steps || ui.view == Overview) {
      ui.held = true;
      anchor = ui.cursor;
      anchorRevision = revision;
      message("RELEASE TO TOGGLE");
    } else if (ui.view == Play && ui.state.sound && !ui.state.panic)
      return send(h, Trigger, ui.channel * 128u + ui.note, revision);
  }
  return L03_IDLE;
}
px_result Renderer::init(uint8_t *target, unsigned bytes) {
  px_view v{target, bytes, 480, 240, 240, PX_565BE, 0};
  y = 240;
  return px_init(&sink, PX_LCD, &v, 255);
}
px_result Renderer::begin(const Screen &s) {
  if (y != 240 || sink.version != PX_VERSION || s.view > Overview ||
      s.channel >= 16 || s.cursor >= 32 || s.state.steps != 32 || s.first > 28)
    return PX_INVALID;
  snapshot = s;
  y = 0;
  return PX_OK;
}
px_result Renderer::tick() {
  if (y == 240)
    return PX_IDLE;
  if (!sink.active.id) {
    tile.paint(y, snapshot);
    if (!++id)
      id = 1;
    px_job j{{tile.rgb, sizeof tile.rgb, 480, 240, 4, PX_565BE, 0},
             id,
             0,
             uint16_t(y)};
    auto rc = px_submit(&sink, &j);
    if (rc != PX_OK)
      return rc;
  }
  auto rc = px_service(&sink, 240);
  if (rc == PX_DONE) {
    y += 4;
    return y == 240 ? PX_DONE : PX_MORE;
  }
  return rc;
}
} // namespace lcd259
