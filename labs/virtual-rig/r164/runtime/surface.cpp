#include "player.hpp"
namespace mm164 {
// R157 stores the step held on press. Change only that SQP1 grid row,
// leaving off-grid rows, unquantized passes and unrelated tracks intact.
constexpr auto gridGate = mini::step * 3 / 4;
static bool grid(const live::Song &before, const live::Song &after, mini::Sequencer &song,
                 bool commit) {
  int delta = 0;
  auto visit = [&](bool add) {
    for (int t = 0; t < 8; t++)
      for (int s = 0; s < 5; s++)
        for (int lane = 0; lane < (t ? 1 : 4); lane++) {
          auto &left = t || !lane ? before.clip[t][s] : before.drums.extra[lane - 1][s];
          auto &right = t || !lane ? after.clip[t][s] : after.drums.extra[lane - 1][s];
          if (!memcmp(&left, &right, sizeof left))
            continue;
          for (int k = 0; k < 32; k++) {
            auto prev = left.steps[k], next = right.steps[k];
            if (prev.key == next.key && prev.vel == next.vel)
              continue;
            if (!commit) {
              delta += !!next.vel - !!prev.vel;
              continue;
            }
            if (!add && prev.vel) {
              for (int i = 0; i < song.rows(); i++) {
                mini::Row row;
                if (song.row(i, row) && !row.pass && row.target.track == t &&
                    row.target.slot == s && row.event.at == k * mini::step &&
                    row.event.gate == gridGate && row.event.midi.a == prev.key &&
                    row.event.midi.b == prev.vel) {
                  song.erase(row.id);
                  break;
                }
              }
            }
            if (add && next.vel)
              song.add({t, s}, {k * mini::step, gridGate, mini::Midi::note(next.key, next.vel)});
          }
        }
  };
  visit(false);
  if (commit)
    visit(true);
  return song.rows() + delta <= mini::maxRows;
}
const char *Player::edit(const apc::State &old, const apc::State &now) {
  if (now.panic && !old.panic) {
    panic();
    return nullptr;
  }
  if (old.panic && !now.panic && !resume())
    return "Panic locked";
  auto &previous = old.song;
  auto &next = now.song;
  int change = -1;
  for (int i = 0; i < 8; i++) {
    if (next.strip[i].program != previous.strip[i].program) {
      if (change >= 0)
        return "Change one sound at a time";
      change = i;
    }
  }
  if (now.recording && (!now.armed || (now.armed & (now.armed - 1))))
    return "Arm one part";
  if (!now.recording && !grid(previous, next, song, false))
    return "Score full";
  int requests = 0;
  for (unsigned i = 0; i < 8; i++)
    if (now.cursor[i].pending != old.cursor[i].pending && now.cursor[i].pending != apc::State::none)
      requests++;
  if (requests && song.pending() + requests > mini::maxRequests)
    return "Launch queue full";
  if (change >= 0 && program(columns[change], Sound(next.strip[change].program)) != Status::ok)
    return error;
  if (now.silence != old.silence) {
    rack.panic();
    tape.stop();
    piano.reset(frame());
    for (auto &voice : sample)
      voice.panic();
    for (auto &insert : fx)
      insert.reset();
    memset(gate, 0, sizeof gate);
  }
  if (next.tempo != previous.tempo)
    song.tempo(next.tempo * 1000);
  if (now.playing != old.playing || now.paused != old.paused) {
    if (now.playing)
      song.play();
    else if (now.paused)
      song.pause();
    else
      song.stop();
  }
  if (!now.recording && old.recording)
    song.endTake();
  for (int i = 0; i < 8; i++) {
    if (next.slot[i] != previous.slot[i] || next.stopped[i] != previous.stopped[i]) {
      song.request({next.stopped[i] ? mini::Op::StopTrack : mini::Op::Launch, {i, next.slot[i]}});
    }
    if (now.cursor[i].pending != old.cursor[i].pending) {
      int slot = now.cursor[i].pending;
      if (slot == apc::State::none) {
        for (int j = song.pending() - 1; j >= 0; --j) {
          mini::Pending q;
          if (song.pending(j, q) && q.request.target.track == i &&
              q.request.when == mini::When::NextBar &&
              (q.request.op == mini::Op::Launch || q.request.op == mini::Op::StopTrack))
            song.cancel(q.request.id);
        }
      } else
        song.request({slot < 0 ? mini::Op::StopTrack : mini::Op::Launch,
                      {i, std::max(slot, 0)},
                      mini::When::NextBar});
    }
    auto &strip = next.strip[i];
    auto &prior = previous.strip[i];
    auto s = columns[i];
    auto &part = settings.slot[s - 1];
    if (strip.volume != prior.volume)
      part.volume = strip.volume;
    auto cc = [&](Byte n, Byte v, Byte &knob) {
      knob = v;
      if (rack.applied(s))
        rack.send({frame(), s, 176, n, v});
    };
    if (strip.pan != prior.pan)
      cc(10, strip.pan, part.patch.pan);
    if (strip.tone != prior.tone)
      cc(74, strip.tone, part.patch.colour);
    if (strip.x != prior.x)
      cc(71, strip.x, part.patch.amount[0]);
    if (strip.y != prior.y)
      cc(72, strip.y, part.patch.amount[1]);
  }
  if (now.recording && !old.recording) {
    int i = 0;
    while (!(now.armed & bit(i + 1)))
      ++i;
    if (!song.overdub(i)) {
      if (!old.playing)
        song.stop();
      return "Recorder unavailable";
    }
  }
  if (!now.recording)
    grid(previous, next, song, true);
  else {
    // The rack dispatch has recorded literal note, CC and release edges.
    // Avoid a second, quantised note from the surface's live preview.
    memcpy(set.song.clip, previous.clip, sizeof previous.clip);
    set.song.drums = previous.drums;
  }
  mix();
  return nullptr;
}
// Bind R157's optional library to the 16 project slots. Selection belongs
// to this view. Activation never changes incoming MIDI maps.
void Player::browse(void *ctx, r135::Key key, int arg) {
  using K = r135::Key;
  auto &v = *static_cast<Browser *>(ctx);
  auto &p = *v.player;
  auto &slot = v.selected;
  if (key == K::Pick && arg < 16)
    slot = arg + 1;
  else if (key == K::Move)
    slot = std::clamp(int(slot) + arg, 1, 16);
  else if (key == K::Bank || key == K::Page)
    slot = 1 + (slot - 1) % 8 + (arg > 0 ? 8 : 0);
  else if (key == K::Enter)
    v.accepted = p.activate(slot) == Status::ok;
  else if (key == K::Builtin)
    v.accepted = p.activate(slot, nullptr, true) == Status::ok;
  else if (key == K::Cancel)
    v.accepted = p.disable(slot) == Status::ok;
  else if (key == K::Program || (key == K::Pick && arg >= 16 && arg < 23)) {
    auto id = key == K::Program ? arg : arg - 16;
    v.accepted = id >= 0 && id < int(Sound::Count) && p.program(slot, Sound(id)) == Status::ok;
  }
}
bool Player::panel(unsigned view, unsigned cable, Byte st, Byte n, Byte v) {
  if (view > 1 || cable > 1 || !heads())
    return false;
  auto &surface = view ? b : a;
  views[view].accepted = true;
  const bool back = surface.panel.page == live::Library && cable == 1 && st == 144 && v && n == 0;
  bool ok = surface.input(frame(), cable, st, n, v);
  if (ok && back)
    surface.panel.setPage(live::MIDI);
  if (!views[view].accepted)
    surface.panel.say(error ? error : "Unavailable");
  return ok && views[view].accepted;
}
} // namespace mm164
