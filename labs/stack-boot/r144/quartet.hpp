#pragma once
#include "alpha.hpp"
#include "mail.hpp"
#include "worker.hpp"
#include <cstdio>
#if !defined(R120_ROLE) || R120_ROLE == 0
#include "flash.hpp"
#include "music.hpp"
#endif
namespace quartet {
using namespace r120;
namespace rt = r117;
using rt::Code;
using U = uint32_t;
using Byte = uint8_t;
constexpr Byte commit = 0x74;
struct Node {
  Plan plan{};
  Gate gate;
  U work = 0, bad = 0;
  void start(U run, rt::Boots boot) {
    plan = {run, 1, run, {boot.id[0], boot.id[1], boot.id[2]}};
    gate.panic();
    gate.play(plan);
    work = bad = 0;
  }
};
template <class DSP> struct Side : Node {
  static constexpr Role role = DSP::role;
  static constexpr unsigned idx = unsigned(role), bit = 1 << idx;
  r119::Endpoint<DSP> endpoint;
  rt::Reservation hold{bit, 0, 0};
  rt::Plan active{};
  void begin(U run, rt::Boots boot) {
    start(run, boot);
    active = {};
    endpoint.reset();
    hold = rt::Reservation(bit, boot.id[0], boot.id[idx]);
  }
  void prime(U k, Wire &tx) {
    tx.begin(plan.peer(role), k);
    tx.seal();
  }
  void step(U k, const Wire *a, const Wire *b, const Wire *c, Wire &tx) {
    // Only a checked decision on A's control channel can advance revision.
    auto candidate = plan;
    if (a && a->read32(6) == plan.revision + 1)
      ++candidate.revision;
    Input ia(a, candidate.peer(Role::A), k), ib(b, plan.peer(Role::B), k),
        ic(c, plan.peer(Role::C), k);
    bool ok = gate.allow(plan, ia, ib, ic) && ia.ok();
    if (ok && candidate.revision != plan.revision) {
      Message m;
      rt::State s;
      ok = getMessage(ia, Role::A, m) && m.opcode == commit &&
           rt::wire::decode(m.payload, m.bytes, s) &&
           s.result == Code::applied && s.appliedAt == k && s.target == k &&
           m.apply == k && s.appliedId == m.request &&
           s.revision == candidate.revision && s.boot.id[0] == plan.boot[0] &&
           s.boot.id[idx] == plan.boot[idx] && s.need == s.got;
      if (ok && (s.need & bit)) {
        const bool keep = (active.parts & s.eligible & bit) != 0;
        ok = hold.resolve(k, s, active) == Code::applied;
        if (ok && keep)
          endpoint.local.revision = s.revision;
        else
          endpoint.reset();
      } else if (active.parts & bit)
        ok = false;
      if (ok)
        plan = candidate;
    }
    tx.begin(plan.peer(role), k + Hop, gate.muted());
    if (!ok) {
      ++bad;
      endpoint.reset();
      tx.seal();
      return;
    }
    rt::Cue offer;
    if (rt::lanes::proposal(ia, role, offer)) {
      auto vote = hold.prepare(offer, k, plan.revision, fit.board[idx], true);
      putMessage(tx, rt::lanes::answer(vote));
    }
    if (active.parts & bit) {
      if constexpr (role == Role::C)
        endpoint.worker.setRoom(active.room);
      if (endpoint.publish(plan, k, ia, tx))
        ++work;
      else
        ++bad;
    }
    tx.seal();
  }
};
#if !defined(R120_ROLE) || R120_ROLE == 0
struct Leader : Node {
  U dryHash=0, soloPeak[5]{}, soloCount[5]{}, dryBlocks=0;
  live::Music music;
  mmb1::Bank flash{};
  r119::Alpha mixer;
  r119::Output out{};
  Stereo haloAudio{}, monitor{};
  rt::Boots boots{};
  rt::Rack rack{{}}, mixRack{{}};
  rt::Cue cue{};
  halo::Client client{};
  halo::Packet mail{}, song{}, future{};
  U now = 0, request = 0, mask = 0, solo = 0, answers = 0, attempt = 0,
    clips = 0, held = 0;
  U good[2]{}, peak[5]{}, hash = 0;
  bool pending = false, bypass = false, initialized = false, askVote = false;
  void begin(U run, rt::Boots boot) {
    start(run, boot);
    if (!initialized) {
      music.init();
      initialized = mmb1::decode(mmb1::embedded, sizeof mmb1::embedded,
                                 flash) == mmb1::Error::ok;
      music.attacks.bind(nullptr, initialized ? &flash : nullptr);
      music.song.master = 48;
      music.song.strip[2].tone = 86;
      music.song.strip[2].pan = 46;
      music.song.audio.wet[3] = music.song.audio.wet[4] = 0;
    }
    music.quiet();
    music.frames = music.drops = 0;
    boots = boot;
    boots.id[3] = 0;
    rack = mixRack = rt::Rack(boots);
    mixer.reset();
    now = request = mask = solo = answers = attempt = clips = held = 0;
    good[0] = good[1] = 0;
    cue = {};
    dryHash = hash = 2166136261u;
    dryBlocks=0;
    memset(soloPeak,0,sizeof soloPeak);
    memset(soloCount,0,sizeof soloCount);
    pending = bypass = askVote = false;
    client = {};
    song = future = {};
    out = {};
    monitor = {};
    haloAudio = {};
    memset(peak, 0, sizeof peak);
  }
  void panic() {
    gate.panic();
    rack.panic();
    mixRack.panic();
    mixer.reset();
    out = {};
    monitor = {};
    haloAudio = {};
    music.quiet();
    pending = askVote = false;
    client.cancel();
    song = future = {};
  }
  Code edit(U id, U base, U parts, U room) {
    if (parts > 14 || room > 1)
      return Code::invalid;
    if (id && id == cue.id && id == rack.read().request)
      return base == cue.base && parts == cue.plan.parts &&
                     room == cue.plan.room
                 ? rack.read().result
                 : Code::conflict;
    rt::Cue next{id, base, now + 96, boots, {}};
    next.plan.parts = Byte(parts);
    next.plan.room = Byte(room);
    auto result = rack.stage(next, now, fit);
    if (result != Code::waiting || id == cue.id)
      return result;
    cue = next;
    request = id;
    askVote = (rack.read().need & rt::D) != 0;
    return rack.ack(1, rt::respond(cue, 1, boots.id[0], Code::ok), now);
  }
  // Called in foreground, independent of audio callbacks.
  bool nextMail() {
    if (pending || gate.muted() || (mask & 8))
      return false;
    if (!client.boot) {
      if (now % 250 != 0)
        return false;
      mail = client.hello(plan.run);
    } else if (askVote && rack.read().pending()) {
      mail = proposal(cue);
      askVote = false;
    } else {
      const U bar = now / 2000 + 1;
      if (!(rack.read().eligible & 8) || bypass || !held || now % 2000 < 1000 ||
          now % 2000 > 1900 || attempt == bar)
        return false;
      halo::Note keys[] = {
          {62, 72, 0, 0}, {65, 68, 0, 0}, {69, 70, 0, 0}, {72, 110, 0, 0}};
      if (!client.request(plan.run, rack.read().revision, bar, bar * 96000,
                          keys, held))
        return false;
      attempt = bar;
      mail = client.query;
    }
    return pending = true;
  }
  void complete(const halo::Packet &p) {
    if (!pending)
      return;
    pending = false;
    if (mail.kind == halo::Hello) {
      if (client.bind(p)) {
        boots.id[3] = client.boot;
        rack.observe(boots);
        mixRack.observe(boots);
      }
    } else if (mail.kind == prepare) {
      rt::Vote v;
      if (voted(p, v))
        rack.ack(8, v, now);
    } else {
      if (client.receive(p, now * 48) == halo::Accepted &&
          client.take(future, now * 48))
        ++answers;
      else {
        client.cancel();
        if (!client.boot) {
          boots.id[3] = 0;
          rack.observe(boots);
          mixRack.observe(boots);
          song = future = {};
        }
      }
    }
  }
  void source(U n, Wire &tx) {
    const auto previous = rack.read().eligible;
    const auto old = rack.read().revision;
    rack.begin(n, boots);
    const auto &s = rack.read();
    auto next = rt::lanes::transport(s, plan.run, plan.epoch);
    tx.begin(next.peer(Role::A), n, gate.muted());
    if (gate.muted()) {
      tx.seal();
      return;
    }
    if (old != s.revision) {
      Byte payload[rt::wire::stateBytes];
      rt::wire::encode(payload, s);
      putMessage(tx, rt::lanes::pack(Role::A, commit, payload, s.appliedId, n));
    } else if (s.pending()) {
      const Role dest = (n & 1) ? Role::B : Role::C;
      unsigned bit = 1u << unsigned(dest);
      if (s.missing() & bit)
        putMessage(tx, rt::lanes::offer(dest, cue));
    }
    Stereo dry;
    Batch notes;
    const Byte keys[] = {62, 65, 69, 72}, vel[] = {72, 68, 70, 110};
    // Every four seconds a new chord. Hold the first for 3.75 seconds.
    const U t = n % 4000;
    if (t == 100 || t == 3850) {
      bool on = t == 100;
      unsigned count = on ? 3 + (n / 4000) % 2 : held;
      for (unsigned i = 0; i < count; i++) {
        Byte st = on ? 0x90 : 0x80, v = on ? vel[i] : 0;
        music.enqueue(live::Music::direct + 2, {0, st, keys[i], v});
        notes.append({0, 2, 1, 3, st, keys[i], v});
      }
      held = on ? count : 0;
    }
    // Hydrate only currently held keys on a newly enabled octave.
    if (!(previous & 2) && (s.eligible & 2) && t != 100)
      for (unsigned i = 0; i < held; i++)
        notes.append({0, 2, 1, 3, 0x90, keys[i], vel[i]});
    music.render(dry.pcm, 48);
    if (!mixer.publish(s, next, n, dry, notes, tx))
      ++bad;
    tx.seal();
  }
  void prime(U n, Wire &tx) { source(n, tx); }
  void layer(U k) {
    haloAudio = {};
    if (k % 2000 == 0) {
      song = future;
      future = {};
      if (song.tag.bar != k / 2000 || song.tag.scene != plan.revision ||
          song.tag.epoch != plan.run || song.tag.boot != client.boot)
        song = {};
    }
    if (!(mixRack.read().eligible & 8) || mask & 8 ||
        song.tag.scene != plan.revision || song.tag.boot != client.boot)
      return;
    for (unsigned j = 0; j < song.count; j++) {
      auto note = song.notes[j];
      int t = int(k % 2000) * 48 - note.step * 6000, len = note.length * 6000;
      if (t < 0 || t >= len)
        continue;
      unsigned hz = note.key == 74   ? 587
                    : note.key == 81 ? 880
                    : note.key == 84 ? 1047
                                     : 0;
      for (int i = 0; i < 48; i++) {
        int x = ((t + i) * hz) % 48000;
        int wave = x < 12000 ? x : x < 36000 ? 24000 - x : x - 48000;
        int y = wave * note.velocity / 300;
        haloAudio.pcm[2 * i] = haloAudio.pcm[2 * i + 1] =
            y * (len - t - i) / len;
      }
    }
  }
  void step(U k, const Wire *a, const Wire *b, const Wire *c, Wire &tx) {
    now = k;
    if (rack.read().appliedAt == k && rack.read().revision != plan.revision) {
      mixRack = rack;
      plan.revision = rack.read().revision;
    }
    Input ia(a, plan.peer(Role::A), k),
        ib((mask & 2) ? nullptr : b, plan.peer(Role::B), k),
        ic((mask & 4) ? nullptr : c, plan.peer(Role::C), k);
    if (!gate.allow(plan, ia, ib, ic)) {
      panic();
      tx.begin(plan.peer(Role::A), k + 3, true);
      tx.seal();
      return;
    }
    rt::lanes::receive(rack, ib, k);
    rt::lanes::receive(rack, ic, k);
    layer(k);
    rt::Stem d{haloAudio.pcm, 8, client.boot, plan.revision,
               plan.run,      k, k,           plan.epoch};
    mixer.receive(mixRack, plan, k, ib, ic, out, 0, d);
    if (k >= 3 && !out.dryValid)
      ++bad;
    clips += out.report.mainClips;
    for (unsigned i = 0; i < 2; i++)
      good[i] += !!(out.report.heard & (2u << i));
    const Stereo *buses[] = {&out.main, &out.dry, &out.bravo, &out.charlie,
                             &haloAudio};
    monitor = bypass ? out.dry : *buses[solo];
    for (unsigned i = 0; i < 5; i++)
      for (auto sample : buses[i]->pcm) {
        U value = sample < 0 ? -sample : sample;
        if (value > peak[i])
          peak[i] = value;
      }
    if (bypass) ++dryBlocks;
    else ++soloCount[solo];
    for (auto sample : out.dry.pcm)
      dryHash = (dryHash ^ uint16_t(sample)) * 16777619u;
    for (auto sample : monitor.pcm) {
      hash = (hash ^ uint16_t(sample)) * 16777619u;
      U level = sample < 0 ? -sample : sample;
      if (!bypass && level > soloPeak[solo]) soloPeak[solo] = level;
    }
    ++work;
    source(k + Hop, tx);
  }
};
#endif
} // namespace quartet
