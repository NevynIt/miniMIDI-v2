#include "player.hpp"
namespace mm164 {
static_assert(sizeof(mm160::Stereo) == 4);
static int column(unsigned s) {
  for (int i = 0; i < 8; i++)
    if (columns[i] == s)
      return i;
  return -1;
}
static short clip(int x) { return short(std::clamp(x, -32768, 32767)); }
bool Player::fail(const char *msg) {
  error = msg;
  ++rejected;
  return false;
}
Status Player::report(Status rc) {
  if (rc != Status::ok)
    fail(mm159::reason(rc));
  return last = rc;
}
Player::Player(Host h)
    : host(h),
      graph({this,
             [](void *p, Byte s, const Event &e) { return static_cast<Player *>(p)->music(s, e); },
             [](void *, uint32_t, const Event &) { return true; }, nullptr,
             [](void *p, Frame) { static_cast<Player *>(p)->reset(); }, nullptr,
             [](void *p, uint16_t mask, uint16_t) {
               auto &x = *static_cast<Player *>(p);
               for (unsigned i = 1; i <= 16; i++)
                 if ((mask & bit(i)) && !x.rack.applied(i) &&
                     !(i >= 15 && (x.settings.streams & bit(i - 14))))
                   return Code::Absent;
               return Code::Ok;
             },
             [](void *p, Byte s, const Event &e) {
               if (e.status == 144 || e.status == 128)
                 static_cast<Player *>(p)->rack.send({e.time, s, e.status, e.a, e.b});
             }}),
      song({this,
            [](void *p, const mini::Output &o) {
              auto &x = *static_cast<Player *>(p);
              if (x.resetting || o.track >= 8)
                return;
              if (x.out)
                x.renderTo(o.frame);
              x.inScore = true;
              x.play(columns[o.track], Byte(o.midi.status & 0xf0), o.midi.a, o.midi.b);
              x.inScore = false;
            }}),
      a(
          set, Rate, [](void *p, const apc::Event &e) { static_cast<Player *>(p)->controller(e); },
          this),
      b(
          set, Rate, [](void *p, const apc::Event &e) { static_cast<Player *>(p)->controller(e); },
          this),
      piano(
          Rate, [](void *p, const p85::Event &e) { static_cast<Player *>(p)->wrap(e); }, this),
      tape({this, h.pages.maxPages ? h.pages.maxPages : 65535, readPage,
            h.pages.write ? writePage : nullptr, h.pages.sync ? syncPage : nullptr}) {
  for (int s = 1; s <= 16; s++)
    settings.slot[s - 1].patch = *mm159::stock(s == 10 ? Sound::Kit : Sound::Tines);
  for (unsigned i = 0; i < 8; i++) {
    for (int k = 0; k < 5; k++)
      song.pattern({int(i), k}, {mini::bar * 2});
    set.song.strip[i].program = i ? 0 : 5;
    set.song.strip[i].volume = 110;
  }
  set.song.tempo = 120;
  song.tempo(120000);
  set.song.midi.wet[0] = 4;
  set.song.midi.wet[4] = 1;
  set.song.audio.wet[0] = 255;
  a.library() = {browse, views};
  b.library() = {browse, views + 1};
  set.context = this;
  set.apply = [](void *p, Frame, const apc::State &old, const apc::State &now) {
    return static_cast<Player *>(p)->edit(old, now);
  };
  for (auto &insert : fx)
    report(insert.load(mm159::stock(Sound::Cascade)->insert[1]));
  auto &config = candidate;
  auto k = config.add(Keys, r158::Keys);
  config.port[k].in.system = bit(16);
  for (auto role : {AKeys, APanel, Piano, BKeys, BPanel})
    config.add(role, r158::Panel);
  auto r = config.add(RackOut, r158::Capture);
  auto s = config.add(Samples, r158::Capture);
  auto f = config.add(Return, r158::Capture);
  auto m = config.add(Main, r158::Playback);
  config.store[0] = config.add(Storage, r158::Read);
  config.stereo(r, m);
  config.stereo(s, m);
  config.stereo(f, m);
  if (graph.apply(config) != Code::Ok)
    fail("factory routing");
  auto bind = [&](Role role, Byte caps, r158::IO io) {
    Ticket t{};
    if (graph.attach({role, caps, r158::Path::Board}, io, t) != Code::Ok)
      fail("audio binding");
  };
  bind(RackOut, r158::Capture, {this, nullptr, [](void *p, Frame, unsigned n, short *dst) {
                                  memcpy(dst, static_cast<Player *>(p)->block, 4 * n);
                                  return true;
                                }});
  bind(Samples, r158::Capture, {this, nullptr, [](void *p, Frame, unsigned n, short *dst) {
                                  memcpy(dst, static_cast<Player *>(p)->voices, 4 * n);
                                  return true;
                                }});
  bind(Return, r158::Capture, {this, nullptr, [](void *p, Frame, unsigned n, short *dst) {
                                 memcpy(dst, static_cast<Player *>(p)->wet, 4 * n);
                                 return true;
                               }});
  bind(Main, r158::Playback,
       {this, nullptr, nullptr, [](void *p, Frame f, unsigned n, const short *src) {
          auto &x = *static_cast<Player *>(p);
          for (unsigned i = 0; i < n; i++) {
            auto lr = x.tape.tick({clip(int(src[i * 2]) * x.set.song.master / 127),
                                   clip(int(src[i * 2 + 1]) * x.set.song.master / 127)});
            if (x.enabled)
              memcpy(x.out + (f - x.base + i) * 2, &lr, 4);
          }
          return true;
        }});
  for (auto s : columns)
    syncPatch(s);
  heads();
}
void Player::syncPatch(unsigned s) {
  auto &slot = settings.slot[s - 1];
  if (auto applied = rack.applied(s))
    slot.patch = *applied;
  int i = column(s);
  if (i < 0)
    return;
  auto &strip = set.song.strip[i];
  strip.volume = slot.volume;
  strip.pan = slot.patch.pan;
  strip.tone = slot.patch.colour;
  strip.x = slot.patch.amount[0];
  strip.y = slot.patch.amount[1];
  strip.program = 7;
  for (unsigned j = 0; j < unsigned(Sound::Count); j++) {
    auto stock = mm159::stock(Sound(j));
    if (!memcmp(&stock->voice, &slot.patch.voice, sizeof stock->voice) &&
        !memcmp(stock->insert, slot.patch.insert, sizeof stock->insert)) {
      strip.program = j;
      break;
    }
  }
}
void Player::mix() {
  bool solo = false;
  for (auto &strip : set.song.strip)
    solo |= strip.solo != 0;
  for (unsigned i = 0; i < 8; i++) {
    auto &strip = set.song.strip[i];
    unsigned s = columns[i];
    if (!rack.applied(s))
      continue;
    Byte v =
        strip.mute || (solo && !strip.solo) || !set.song.audio.connected(0, i) ? 0 : strip.volume;
    rack.send({frame(), Byte(s), 176, 7, v});
  }
}
Status Player::activate(unsigned s, const mm159::Patch *patch, bool single) {
  if (!s || s > 16 || (s >= 15 && (settings.streams & bit(s - 14))))
    return report(Status::invalid);
  if (!patch && rack.applied(s) && !single && (graph.patch().enabled & bit(s)))
    return report(Status::ok);
  candidate = graph.patch();
  candidate.enabled =
      single ? uint16_t(bit(s) | (settings.streams << 14)) : uint16_t(candidate.enabled | bit(s));
  // Check routing and held remaps before cutting voices in single mode.
  if (graph.blocks(candidate))
    return report(Status::busy);
  // Admission includes already bound physical paths. A direct patch editor may
  // have deliberately disabled delivery to other loaded slots.
  if (single && settings.streams)
    return report(Status::busy);
  const auto &want = patch ? *patch : settings.slot[s - 1].patch;
  auto rc = rack.select(s, want, single ? mm159::Mode::single : mm159::Mode::multi);
  if (rc != Status::ok)
    return report(rc);
  if (graph.apply(candidate) != Code::Ok) {
    rack.disable(s);
    return report(Status::busy);
  }
  syncPatch(s);
  rack.send({frame(), Byte(s), 176, 7, settings.slot[s - 1].volume});
  mix();
  return report(Status::ok);
}
Status Player::program(unsigned s, Sound sound, bool single) {
  auto patch = mm159::stock(sound);
  return patch ? activate(s, patch, single) : report(Status::unavailable);
}
Status Player::disable(unsigned s) {
  if (!s || s > 16 || !rack.applied(s))
    return report(Status::invalid);
  candidate = graph.patch();
  candidate.enabled &= ~bit(s);
  if (graph.apply(candidate) != Code::Ok)
    return report(Status::busy);
  syncPatch(s);
  rack.disable(s);
  if (!rack.demand().pages)
    for (auto &f : fx)
      f.reset();
  return report(Status::ok);
}
Status Player::configure(unsigned s, unsigned low, unsigned high) {
  auto rc = rack.configure(s, low, high);
  if (rc == Status::ok) {
    settings.slot[s - 1].minimum = low;
    settings.slot[s - 1].limit = high;
  }
  return report(rc);
}
bool Player::streams(Byte mask) {
  if (mask > 3)
    return fail("stream mask");
  for (int i = 0; i < 2; i++)
    if (mask & bit(i + 1)) {
      if (rack.applied(15 + i))
        return fail("unload synth first");
      if (!sample[i].ready()) {
        auto rc = sample[i].load(project, assets[i], 60);
        if (rc != mm161::Status::ok)
          return fail(assets[i]);
      }
    }
  auto old = settings.streams;
  candidate = graph.patch();
  candidate.enabled = (candidate.enabled & ~(old << 14)) | (mask << 14);
  settings.streams = mask;
  if (graph.apply(candidate) != Code::Ok) {
    settings.streams = old;
    return fail("release stream first");
  }
  for (int i = 0; i < 2; i++)
    if (!(mask & bit(i + 1))) {
      sample[i].detach();
      memset(waiting[i], 0, sizeof waiting[i]);
      memset(owner[i], 0, sizeof owner[i]);
    }
  return true;
}
bool Player::music(Byte s, const Event &e) {
  if (e.time != frame())
    return fail("frame mismatch");
  if (host.event)
    host.event(host.context, s, e);
  if (e.status >= 240) {
    ++systems;
    clock = e;
    clockPending = true;
    return true;
  }
  if (!inScore && song.transport().recorder == column(s) && column(s) >= 0)
    if (!song.input(mini::Input::Record, {e.status, e.a, e.b}))
      fail("record full");
  if (s >= 15 && (settings.streams & bit(s - 14))) {
    int i = s - 15;
    auto &v = sample[i];
    auto &n = waiting[i][e.a];
    auto &pos = owner[i][e.a];
    if (e.status == 144 && e.b) {
      if (n == 65535) {
        fail("sample FIFO full");
        return true;
      }
      n++;
      auto r = v.note(e.a, e.b);
      if (r == mm161::Status::ok)
        pos = n;
      else
        fail(mm161::reason(r));
    } else if ((e.status == 128 || e.status == 144) && n) {
      --n;
      if (pos && !--pos)
        v.off(e.a);
    } else if (e.status == 176 && (e.a == 120 || e.a == 123)) {
      v.panic();
      memset(waiting[i], 0, sizeof waiting[i]);
      memset(owner[i], 0, sizeof owner[i]);
    }
    return true;
  }
  // Program change must not inherit single mode from an earlier explicit selection.
  auto rc = e.status == 192 ? (mm159::stock(Sound(e.a))
                                   ? rack.select(s, *mm159::stock(Sound(e.a)), mm159::Mode::multi)
                                   : Status::unavailable)
                            : rack.send({frame(), s, e.status, e.a, e.b});
  report(rc);
  if (rc == Status::ok && (e.status == 192 || e.status == 176)) {
    if (e.status == 176 && e.a == 7)
      settings.slot[s - 1].volume = e.b;
    syncPatch(s);
    mix();
  }
  return true;
}
bool Player::play(Byte s, Byte status, Byte n, Byte v) {
  if (resetting)
    return true;
  if (status >= 240)
    return fail("use mapped System input");
  auto count = rejected;
  auto rc = graph.play(s, {frame(), status, n, v});
  return rc == Code::Ok ? count == rejected : fail(r158::reason(rc));
}
Code Player::attach(uint32_t key, Ticket &t, r158::Path path) {
  auto caps = key >= AKeys && key <= BPanel ? r158::Panel : r158::Keys;
  auto rc = graph.attach({key, Byte(caps), path}, {}, t);
  if (rc == Code::Ok) {
    if (key == AKeys || key == APanel) {
      if (!a.connected())
        a.connect(frame());
    }
    if (key == BKeys || key == BPanel) {
      if (!b.connected())
        b.connect(frame());
    }
    if (key == Piano && !piano.attached())
      piano.attach(frame(), piano.profile());
  }
  return rc;
}
Code Player::detach(Ticket t) {
  auto rc = graph.detach(t, frame());
  if (rc != Code::Ok)
    return rc;
  if (t.key == Piano)
    piano.detach(frame());
  if (t.key == AKeys || t.key == APanel)
    a.disconnect(frame());
  if (t.key == BKeys || t.key == BPanel)
    b.disconnect(frame());
  return rc;
}
Code Player::receive(Ticket t, Byte st, Byte n, Byte v) {
  auto count = rejected;
  auto rc = graph.receive(t, {frame(), st, n, v});
  if (rc != Code::Ok)
    return rc;
  if (clockPending) {
    clockPending = false;
    if (clock.status == 248 || clock.status == 250 || clock.status == 251 || clock.status == 252 ||
        clock.status == 242)
      song.input(mini::Input::Clock, {clock.status, clock.a, clock.b});
  }
  if (t.key == Piano)
    return piano.input(frame(), st, n, v) && count == rejected ? Code::Ok : Code::Invalid;
  if (t.key == AKeys || t.key == APanel || t.key == BKeys || t.key == BPanel)
    return panel(t.key >= BKeys, t.key == APanel || t.key == BPanel, st, n, v) && count == rejected
               ? Code::Ok
               : Code::Invalid;
  if (count != rejected)
    return Code::Unsupported;
  return rc;
}
void Player::wrap(const p85::Event &e) {
  if (resetting)
    return;
  switch (e.kind) {
  case p85::Kind::Local:
    play(columns[e.target], e.status, e.data1, e.data2);
    break;
  case p85::Kind::Drum:
    play(10, e.status, e.data1, e.data2);
    break;
  case p85::Kind::Sustain:
    for (Byte s : columns)
      if (rack.applied(s))
        play(s, 176, 64, e.data2);
    break;
  case p85::Kind::Record:
    if (e.data2) {
      if (song.transport().recorder >= 0)
        song.endTake();
      else if (!song.overdub(a.panel.t))
        fail("recorder unavailable");
    }
    break;
  case p85::Kind::Refused:
    fail("piano refused");
    break;
  case p85::Kind::External:
    if (host.external)
      host.external(host.context, e);
    else
      fail("external output absent");
    break;
  default:
    if (host.external)
      host.external(host.context, e);
    break;
  }
}
void Player::controller(const apc::Event &e) {
  if (resetting)
    return;
  for (unsigned i = 0; i < 8; i++)
    if ((e.wet | e.dry) & bit(i + 1)) {
      Byte s = columns[i];
      if (e.path == apc::Path::Preview) {
        if (gate[s - 1])
          play(s, 128, preview[s - 1], 0);
        gate[s - 1] = frame() + 3600;
        preview[s - 1] = e.a;
      }
      // Velocity-only MIDI effects preserve paired pitch through live edits.
      int v = e.b;
      auto velocity = [&](int fx) {
        if (e.status == 144 && v) {
          if (fx == 1)
            v = std::max(1, v / 2);
          if (fx == 2)
            v = std::min(127, v + 20);
          if (fx == 3)
            v = 96;
          if (fx == 4)
            v = 128 - v;
        }
      };
      if (e.wet & bit(i + 1))
        velocity(e.sourceFX());
      velocity(e.sinkFX(i));
      play(s, e.status, e.a, Byte(v));
    }
}
void Player::service() {
  for (auto &s : sample)
    if (s.ready() && s.active()) {
      auto rc = s.service();
      if (rc != mm161::Status::ok)
        fail(mm161::reason(rc));
    }
  if (tape.active() && tape.service(4) != mm160::Status::ok)
    fail(mm160::reason(tape.fault()));
}
bool Player::renderTo(Frame end) {
  if (end == frame())
    return true;
  if (!out || end < frame() || end - frame() > 48)
    return fail("slice");
  auto start = frame();
  unsigned n = end - start;
  rack.render(block, n);
  for (unsigned j = 0; j < 2 * n; j++)
    wet[j] = short(int(fx[j % 2].tick(block[j], 64)) * settings.send / 127);
  memset(voices, 0, n * 4);
  for (auto &v : sample)
    if (v.active()) {
      short tmp[96];
      v.render(tmp, n);
      if (v.state != mm161::Status::ok)
        fail(mm161::reason(v.state));
      for (unsigned j = 0; j < n * 2; j++)
        voices[j] = clip(int(voices[j]) + tmp[j]);
    }
  auto code = graph.render(start, n, work);
  return code == Code::Ok || fail(r158::reason(code));
}
bool Player::render(short *stereo, unsigned length) {
  if (!stereo || out || !length || length > UINT32_MAX / 4 || frame() > UINT64_MAX - length)
    return false;
  base = frame();
  out = stereo;
  memset(stereo, 0, length * 4);
  auto end = base + length;
  auto errors = rejected;
  while (frame() < end) {
    auto now = frame();
    if (piano.attached())
      piano.advance(now);
    Frame next = std::min(end, now + 48);
    if (tape.active()) {
      next = std::min(
          next, now + std::min<unsigned>(480 - tape.cursor() % 480, tape.frames() - tape.cursor()));
    }
    if (piano.nextFrame() > now)
      next = std::min(next, piano.nextFrame());
    for (unsigned i = 0; i < 16; i++)
      if (gate[i]) {
        if (gate[i] <= now) {
          gate[i] = 0;
          play(i + 1, 128, preview[i], 0);
        } else
          next = std::min(next, gate[i]);
      }
    service();
    bool active = tape.active();
    song.advance(next - now);
    renderTo(next);
    if (active && !tape.active() && tape.fault() != mm160::Status::ok)
      fail(mm160::reason(tape.fault()));
    if (frame() != next) {
      out = nullptr;
      return fail("clock stalled");
    }
    service();
  }
  out = nullptr;
  return errors == rejected;
}
void Player::reset() {
  resetting = true;
  piano.reset(frame());
  song.panic();
  tape.stop();
  rack.panic();
  for (auto &s : sample)
    s.panic();
  for (auto &e : fx)
    e.reset();
  memset(gate, 0, sizeof gate);
  memset(waiting, 0, sizeof waiting);
  memset(owner, 0, sizeof owner);
  set.panicNow();
  clockPending = false;
  resetting = false;
}
void Player::panic() { graph.panic(frame()); }
bool Player::resume() {
  if (graph.resume(frame()) != Code::Ok)
    return false;
  set.panic = false;
  return true;
}
bool Player::feedback(unsigned view, apc::Feedback &image) {
  if (view > 1 || !heads() || !(view ? b : a).feedback(frame(), image))
    return false;
  for (unsigned i = 0; i < 8; i++)
    if (!rack.applied(columns[i]))
      image.keys[i] = 0;
  if ((view ? b : a).panel.page == live::Library) {
    auto s = views[view].selected;
    for (unsigned i = 0; i < 40; i++) {
      unsigned color = 0;
      if (i < 16)
        color = (graph.patch().enabled & bit(i + 1)) ? 21 : 41;
      if (i >= 16 && i < 23)
        color = 49;
      if (i == 32 || i == 33 || i == 34 || i == 35 || i == 36)
        color = 3;
      if (i == 37)
        color = 9;
      if (i == 38)
        color = 5;
      if (i == 39)
        color = 21;
      image.lamps[i] = live::panelPacket(i, (i + 1 == s ? 0x9600 : 0x9100) | color);
    }
  }
  return true;
}
} // namespace mm164
